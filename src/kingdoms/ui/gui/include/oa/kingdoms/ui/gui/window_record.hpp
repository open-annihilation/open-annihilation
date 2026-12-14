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
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

struct DesktopRecords;

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_window_record() noexcept;

#pragma pack(push, 1)

/// A catalog entry holds the identifier followed by a reference to its name.
struct NameId {
    uint32_t id{};
    oa_ref32 name{};
};

/// Byte positions delimiting the catalog's entries, after its five leading bytes.
struct NameCatalog {
    uint8_t lead[5]{};
    oa_ref32 begin{};
    oa_ref32 end{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(NameId, 8);
OA_ASSERT_OFFSET(NameId, id, 0);
OA_ASSERT_OFFSET(NameId, name, 4);
OA_ASSERT_SIZE(NameCatalog, 13);
OA_ASSERT_OFFSET(NameCatalog, begin, 5);
OA_ASSERT_OFFSET(NameCatalog, end, 9);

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

/// Looks up a name in catalog order, stopping before the end reference.
///
/// @param name text to find, or null
/// @param catalog screen's catalog reference, or zero
/// @param store resolves the catalog, entries and strings
/// @return first matching id or zero
/// @quirk Only ASCII letters ignore case.
[[nodiscard]] uint32_t
gui_find_id_for_name(const char* name, oa_ref32 catalog, const ToolkitStore& store);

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

/// Replaces a shared font, retaining the new handle when live.
///
/// @param records font services
/// @param window owner of the font
/// @param font handle, negative to clear
void util_set_handle_ref(const DesktopRecords& records, KingdomsWindow& window, int32_t font);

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

/// Checks the window class name with case-sensitive matching.
///
/// @param name class name to test, or null
/// @return true only for the exact name "Window"
[[nodiscard]] bool window_class_name_is(const char* name);

/// Raises a window and then its parent, or raises it on the desktop.
///
/// @param records desktop and parent handlers
/// @param window window to bring to the front
void window_raise(const DesktopRecords& records, KingdomsWindow& window);

/// Handles Tab and forwards other keys to the parent.
///
/// @param records desktop and key handlers
/// @param window recipient
/// @param message key press, or null
/// @return whether the key was handled
/// @quirk Only the low byte of the key test determines direction, and only
/// the low byte of the reply is meaningful. Higher bytes can hold message data.
[[nodiscard]] bool window_key_down(
    const DesktopRecords& records, KingdomsWindow& window, const WindowMessage* message
);

/// Looks up a nonempty state name and assigns its image.
///
/// @param window owner of the state
/// @param name state name
/// @param text image name
/// @param option image option
/// @param hooks state lookup and frame services
void gui_set_named_state_frame(
    KingdomsWindow& window,
    const char* name,
    const char* text,
    int32_t option,
    const WindowHooks& hooks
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

/// Looks up a nonempty state name and assigns its caption.
///
/// @param window owner of the state
/// @param name state name
/// @param text caption
/// @param style caption style
/// @param hooks state lookup
/// @param records text services
void gui_set_named_state_text(
    KingdomsWindow& window,
    const char* name,
    const char* text,
    int32_t style,
    const WindowHooks& hooks,
    const DesktopRecords& records
);

/// Replaces the help text, using the default style.
///
/// @param window owner of the text
/// @param text new text or null to clear
/// @param records text services
/// @quirk Only -1 suppresses release, even for other negative handles.
void gui_set_widget_text(KingdomsWindow& window, const char* text, const DesktopRecords& records);

/// Loads a state's sound by name, ignoring indices outside the state count.
///
/// @param window owner of the sound
/// @param index zero-based state number
/// @param name sound name, empty or null to clear
/// @param records sound store and release
/// @param hooks sound loader
void gui_set_state_sample(
    KingdomsWindow& window,
    int32_t index,
    const char* name,
    const DesktopRecords& records,
    const WindowHooks& hooks
);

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
