// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window events and dialog construction.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// Carries a pointer event in screen coordinates.
struct WindowMessage {
    int32_t code{};
    int32_t key{};
    int32_t x{};
    int32_t y{};
    uint32_t buttons{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(WindowMessage, 20);
OA_ASSERT_OFFSET(WindowMessage, code, 0);
OA_ASSERT_OFFSET(WindowMessage, key, 4);
OA_ASSERT_OFFSET(WindowMessage, x, 8);
OA_ASSERT_OFFSET(WindowMessage, y, 12);
OA_ASSERT_OFFSET(WindowMessage, buttons, 16);

/// Connects windows to the desktop's pointer and its cursors.
/// Each operation is required on the paths that use it. A missing operation ends the program.
struct WindowHooks {
    void* context{};
    /// Returns the captured window or null if none. Required on mouse moves.
    const KingdomsWindow* (*captured)(void*){};
    /// Tests a point in pixels and returns a byte. Required without capture by this window.
    uint8_t (*hit)(void*, KingdomsWindow&, int32_t x, int32_t y){};
    /// Selects the cursor by id. Required on capture or a hit.
    void (*set_cursor)(void*, int32_t id){};
    /// Loads a cursor by file and sequence, returning its handle or -1.
    int32_t (*load_cursor_pair)(void*, const char* first, const char* second){};
};

struct DesktopRecords;

/// Builds the base record of a window or control.
struct Window {
    /// Initializes a fresh window with two states and an opaque white brush.
    ///
    /// @param[out] window storage for the window
    /// @param calls reference to the window operations
    /// @param records state row storage and brush services
    /// @return the same window
    static KingdomsWindow&
    construct(KingdomsWindow& window, oa_ref32 calls, const DesktopRecords& records);

    /// Releases the children, name, handles and storage of a detached window.
    ///
    /// @param[in,out] window record retained by the owner
    /// @param window_calls operations used while releasing the window
    /// @param object_calls operations left on the empty base object
    /// @param records desktop and resource stores
    static void destroy(
        KingdomsWindow& window,
        oa_ref32 window_calls,
        oa_ref32 object_calls,
        const DesktopRecords& records
    );
};

/// Provides dialog operations on a window-sized record.
struct Dialog {
    /// Initializes a window and then installs the dialog's operations.
    ///
    /// @param[out] dialog storage for the dialog
    /// @param calls reference to the dialog operations
    /// @param window_calls reference to the base window operations
    /// @param records state row storage and brush services
    /// @return the same dialog
    static KingdomsDialog& construct(
        KingdomsDialog& dialog, oa_ref32 calls, oa_ref32 window_calls, const DesktopRecords& records
    );

    /// Handles a left press, sounding the refusal beep outside the dialog.
    ///
    /// @param dialog dialog receiving the press
    /// @param message pointer event in screen pixels
    /// @param records window store, point test and beep service
    /// @return true even for a press outside the dialog
    [[nodiscard]] static bool
    left_down(KingdomsWindow& dialog, const WindowMessage& message, const DesktopRecords& records);

    /// Handles a right press, sounding the refusal beep outside the dialog.
    ///
    /// @param dialog dialog receiving the press
    /// @param message pointer event in screen pixels
    /// @param records window store, point test and beep service
    /// @return true even for a press outside the dialog
    [[nodiscard]] static bool
    right_down(KingdomsWindow& dialog, const WindowMessage& message, const DesktopRecords& records);

    /// Handles a middle press, sounding the refusal beep outside the dialog.
    ///
    /// @param dialog dialog receiving the press
    /// @param message pointer event in screen pixels
    /// @param records window store, point test and beep service
    /// @return true even for a press outside the dialog
    [[nodiscard]] static bool middle_down(
        KingdomsWindow& dialog, const WindowMessage& message, const DesktopRecords& records
    );
};

/// Selects the window cursor on capture or when the pointer hits the window.
///
/// @param[in,out] window recipient of the mouse move
/// @param message pointer event in screen pixels, or null
/// @param hooks desktop capture, hit testing and cursor selection
/// @return true for every non-null event, including a miss
[[nodiscard]] bool gui_is_hit_or_manager(
    KingdomsWindow& window, const WindowMessage* message, const WindowHooks& hooks
);

/// Loads the console label from the source control's text record.
///
/// The type code is consumed before the label reads its fields. Its separating
/// space remains at the start of the record.
///
/// @param[out] destination console label receiving the record
/// @param source control supplying the type code and fields
/// @param hooks operations for writing the source and reading the destination
void gui_load_console_static(
    KingdomsWindow& destination, const KingdomsWindow& source, const RoomListHooks& hooks
);

} // namespace oa::kingdoms::ui::gui
