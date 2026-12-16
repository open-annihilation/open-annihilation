// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window events, child search and dialog construction.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>
#include <span>
#include <string_view>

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

/// Connects windows to the desktop and its record and image stores.
/// Each operation is required on the paths that use it. A missing operation ends the program.
struct WindowHooks {
    void* context{};
    /// Reads one child reference from the specified vector slot. Required for nonempty lists.
    oa_ref32 (*child_at)(void*, oa_ref32 slot){};
    /// Resolves a nonzero child reference. Required when descending into a subtree.
    const KingdomsWindow& (*window)(void*, oa_ref32 child){};
    /// Returns the captured window or null if none. Required on mouse moves.
    const KingdomsWindow* (*captured)(void*){};
    /// Tests a point in pixels and returns a byte. Required without capture by this window.
    uint8_t (*hit)(void*, KingdomsWindow&, int32_t x, int32_t y){};
    /// Selects the cursor by id. Required on capture or a hit.
    void (*set_cursor)(void*, int32_t id){};
    /// Resolves the start of the frame array. Required for an in-range state.
    int32_t* (*frames)(void*, oa_ref32 begin){};
    /// Releases the old image. Required for a nonnegative frame id.
    void (*release_frame)(void*, int32_t id){};
    /// Loads a named frame and returns its id or -1. Required for a nonempty name.
    int32_t (*load_frame)(void*, const char* name, int32_t option){};
    /// Asks the window's state-name slot for a signed index, -1 when unknown.
    int32_t (*state_index)(void*, KingdomsWindow&, const char* name){};
    /// Loads a cursor by file and sequence, returning its handle or -1.
    int32_t (*load_cursor_pair)(void*, const char* first, const char* second){};
    /// Loads one named state sound, returning its handle or -1.
    int32_t (*load_sound)(void*, const char* name){};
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

/// Clears desktop holds, closes children and unlinks the window without freeing it.
///
/// @param[in,out] window window to detach
/// @param records desktop, closing and deletion services
void util_destroy_node(KingdomsWindow& window, const DesktopRecords& records);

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

/// Searches descendants in child order, visiting each subtree before the next sibling.
///
/// @param window root of the tree, excluded from the search
/// @param target window reference to find, or zero for no window
/// @param hooks child vector and window access
/// @return true if a nonzero child reference matches the target
[[nodiscard]] bool
gui_has_descendant(const KingdomsWindow& window, oa_ref32 target, const WindowHooks& hooks);

/// Selects the window cursor on capture or when the pointer hits the window.
///
/// @param[in,out] window recipient of the mouse move
/// @param message pointer event in screen pixels, or null
/// @param hooks desktop capture, hit testing and cursor selection
/// @return true for every non-null event, including a miss
[[nodiscard]] bool gui_is_hit_or_manager(
    KingdomsWindow& window, const WindowMessage* message, const WindowHooks& hooks
);

/// Replaces a state's image, releasing its old frame before loading another.
///
/// @param[in,out] window owner of the frame array
/// @param state zero-based state index, ignored outside the state count
/// @param name image name, null or empty to clear the frame
/// @param option image loading option
/// @param hooks frame array and image services
void gui_set_slot_string(
    KingdomsWindow& window,
    int32_t state,
    const char* name,
    int32_t option,
    const WindowHooks& hooks
);

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_window() noexcept;

/// Reads the frame id for the current window state.
///
/// @param window window with a valid frame entry at its signed state index
/// @param store resolves the start of the window's array of 32-bit frame ids
/// @return the complete signed id, including -1 for an empty frame
/// @quirk A negative state index selects an entry before the start of the array.
[[nodiscard]] int32_t gui_edit_state_word(const KingdomsWindow& window, const ToolkitStore& store);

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
