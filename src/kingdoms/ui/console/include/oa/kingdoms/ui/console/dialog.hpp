// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The in-game console dialog: open, close, bottom placement, keys, and the
// unit-mask selector.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::console {

/// Console dialog. The height, the two recipient sets and the edit line are the fields
/// the key and placement routines read. The carried bytes stay with the dialog. `edit`
/// is the edit line's 32-bit reference, 0 for none; `edit_text` resolves it.
#pragma pack(push, 1)

struct ConsoleDialog {
    KingdomsDialog window{};
    uint8_t carried_after_window[0x28] = {};
    uint8_t command_recipients[10] = {};
    uint8_t chat_recipients[10] = {};
    uint8_t editing = 0;
    oa_ref32 edit = 0;
};

#pragma pack(pop)

OA_ASSERT_SIZE(ConsoleDialog, 0xba);
OA_ASSERT_OFFSET(ConsoleDialog, window, 0);
OA_ASSERT_OFFSET(ConsoleDialog, window.height, 0x10);
OA_ASSERT_OFFSET(ConsoleDialog, carried_after_window, 0x79);
OA_ASSERT_OFFSET(ConsoleDialog, command_recipients, 0xa1);
OA_ASSERT_OFFSET(ConsoleDialog, chat_recipients, 0xab);
OA_ASSERT_OFFSET(ConsoleDialog, editing, 0xb5);
OA_ASSERT_OFFSET(ConsoleDialog, edit, 0xb6);

/// Key event. Only the code is read here; the same pointer is passed on for any other key.
#pragma pack(push, 1)

struct ConsoleKeyEvent {
    uint8_t carried[4] = {};
    int32_t code = 0;
};

#pragma pack(pop)

OA_ASSERT_SIZE(ConsoleKeyEvent, 8);
OA_ASSERT_OFFSET(ConsoleKeyEvent, code, 4);

/// Sixteen selection words. A parse that does not match leaves every word zero.
struct UnitMask {
    uint32_t word[16] = {};
};

OA_ASSERT_SIZE(UnitMask, 64);

/// Supplies dialog operations. A missing operation ends the program when reached.
///
/// `get_dialog` and `set_dialog` read and write the game's 32-bit console slot.
/// `construct_dialog` takes ownership of the fresh store block and returns the reference
/// to publish, which can differ from that block. `finish_window` sees the published
/// reference, even when zero. `detach_dialog` may clear or replace the slot.
/// `destroy_dialog_body` runs with flag 1 and leaves release to the store.
/// Each operation resolves references only for its own use.
/// `close_edit` returns its full result, and the key routine keeps every bit above the low
/// byte. `dispatch_command` receives the text after the leading '+' and the flag 1, and its
/// full result is kept the same way when the line is not sent. `send_line` receives the seat,
/// the ten player recipient bytes, the line, 4 and 0. `edit_text` returns the
/// characters of the toolkit's KingdomsSingleEdit::text for the opaque reference `edit`.
/// They must remain valid for the line copy. Null means an empty line. `focus_edit`
/// receives the dialog's `edit` reference. `other_key` returns its full result.
struct DialogHooks {
    void* context = nullptr;
    oa_ref32 (*get_dialog)(void* context) = nullptr;
    void (*set_dialog)(void* context, oa_ref32 dialog) = nullptr;
    oa_ref32 (*construct_dialog)(void* context, oa_ref32 storage) = nullptr;
    int32_t (*finish_window)(void* context, oa_ref32 dialog) = nullptr;
    void (*detach_dialog)(void* context, oa_ref32 dialog) = nullptr;
    void (*destroy_dialog_body)(void* context, oa_ref32 dialog, int32_t flag) = nullptr;
    int32_t (*close_edit)(void* context, ConsoleDialog* dialog) = nullptr;
    int32_t (*dispatch_command)(void* context, const char* text, int32_t flag) = nullptr;
    void (*send_line)(
        void* context,
        ::oa::kingdoms::KingdomsPlayer* player,
        std::span<const uint8_t, 10> recipients,
        const char* text,
        int32_t kind,
        int32_t extra
    ) = nullptr;
    const char* (*edit_text)(void* context, oa_ref32 edit) = nullptr;
    void (*focus_edit)(void* context, oa_ref32 edit) = nullptr;
    int32_t (*other_key)(void* context, ConsoleDialog* dialog, const ConsoleKeyEvent* event) =
        nullptr;
};

/// Supplies selection operations. A missing operation ends the program when reached.
///
/// `token_count` returns the current count after each word. `token_word` returns
/// a terminated word, falling back to the supplied text for an absent index.
/// `has_operator`, `is_definition` and `is_category` are nonzero on a match.
/// `compile_expression` and `compile_name` receive the joined text and return all
/// sixteen words by value. Only a failed match skips compilation.
/// `apply_mask` always runs, with the mask and the two arguments the selector was given.
struct SelectHooks {
    void* context = nullptr;
    int32_t (*token_count)(void* context, const void* tokens) = nullptr;
    const char* (*token_word)(void* context, const void* tokens, int32_t index, const void* names) =
        nullptr;
    int32_t (*has_operator)(void* context, const char* text) = nullptr;
    UnitMask (*compile_expression)(void* context, const char* text) = nullptr;
    int32_t (*is_definition)(void* context, const char* text) = nullptr;
    int32_t (*is_category)(void* context, const char* text) = nullptr;
    UnitMask (*compile_name)(void* context, const char* text) = nullptr;
    void (*apply_mask)(void* context, const UnitMask& mask, int32_t add_flag, int32_t on_screen) =
        nullptr;
};

/// State shared by successive key presses. Both positions start at zero and
/// count the matched characters of their respective phrases.
struct DisplayKeys {
    int32_t profile{};
    int32_t rate{};
    uint8_t frame_rate{};
    uint8_t unlocked{};
};

/// Matches +showprofile and +showframerate and cycles the display once unlocked.
///
/// @param[in,out] state phrase positions, frame-rate display and cycle permission
/// @param[in,out] timer phase samples to show or hide
/// @param key full key code, with ASCII capitals accepted as lower case
/// @return 1 for the unlocked cycle key, 0 for all other input
/// @quirk Repeating the previous letter keeps the prefix. A plus starts both
///        phrases again, even in the middle of a match.
int32_t console_handle_display_key(DisplayKeys& state, KingdomsPhaseTimer& timer, int32_t key);

/// Services for opening the console. Both operations are required when reached.
struct ConsoleOpenHooks {
    void* context{};
    /// Resolves an occupied seat's player_info to its network setup. Null ends the program.
    const KingdomsNetPlayerSetup& (*setup)(void* context, oa_ref32 info){};
    /// Sets the edit's length_limit to the nonnegative character limit. No result.
    /// Null ends the program.
    void (*set_length_limit)(void* context, KingdomsSingleEdit& edit, int32_t limit){};
    /// Method table installed before the screen loads.
    oa_ref32 console_calls{};
};

/// Builds the in-game console, enables scrolling on its edit line and chooses
/// the initial recipients for commands and chat.
///
/// @param[in,out] dialog fresh console block owned by the window store
/// @param[in,out] game current match phase and player seats
/// @param[in,out] menu screen counters and help text scratch space
/// @param screens frontend dialog, screen and cursor services
/// @param desktop window store and class checks
/// @param hooks console method table, player setup and edit limit
/// @return the same dialog with both recipient lists filled
/// @quirk A zero unit limit excludes a seat only when its built count is nonzero.
ConsoleDialog& console_construct_dialog(
    ConsoleDialog& dialog,
    KingdomsGame& game,
    frontend::screens::ScreenMenuState& menu,
    const frontend::screens::ScreenHooks& screens,
    const gui::DesktopRecords& desktop,
    const ConsoleOpenHooks& hooks
);

/// Chooses the console's first recipients for commands and chat, as building
/// the console does: each occupied seat whose setup names a player, with status
/// 2 or 3, an index other than 10, and a unit limit or no built count.
///
/// @param[in,out] dialog console whose two recipient lists are filled
/// @param game player seats
/// @param hooks player setup, reached for each occupied seat
/// @quirk A zero unit limit excludes a seat only when its built count is nonzero.
void console_choose_recipients(
    ConsoleDialog& dialog, const KingdomsGame& game, const ConsoleOpenHooks& hooks
);

/// Opens the console when the game slot is empty. Stores the constructed reference
/// before finishing. Allocation failure stores zero and still calls finish.
///
/// @param store supplies a fresh dialog block
/// @param hooks game slot, construct and finish operations
/// @return the full finish result. An occupied slot is unchanged and has no meaningful result.
int32_t console_create_dialog(const gui::ToolkitStore& store, const DialogHooks& hooks);

/// Detaches the current dialog and re-reads the slot. Tears down any remaining
/// dialog with flag 1, releases it once, then clears the slot.
///
/// @param store owns the live dialog blocks
/// @param hooks game slot, detach and teardown operations
void console_destroy_dialog(const gui::ToolkitStore& store, const DialogHooks& hooks);

/// Screen row of a dialog whose bottom sits 8 pixels above the desktop bottom.
/// @param desktop desktop height in pixels
/// @param height dialog height in pixels
/// @return the top row
[[nodiscard]] inline int32_t console_dialog_bottom_y(int32_t desktop, int32_t height) {
    return static_cast<int32_t>(
        static_cast<uint32_t>(desktop) - 8u - static_cast<uint32_t>(height)
    );
}

/// Moves the dialog to x = 0 and y = desktop height - 8 - the dialog height.
/// The toolkit clamps the position and carries children by the applied delta.
///
/// @param dialog console dialog to move
/// @param access GUI store, hooks and desktop
/// @return the final child position with its low byte set to 1
/// @quirk An empty child vector leaves the begin reference, even with reserved space.
/// Otherwise the walk leaves the end reference.
int32_t console_place_dialog_bottom(ConsoleDialog& dialog, const gui::ToolkitAccess& access);

/// Handles one key for the console dialog.
///
/// Enter with no edit line returns 1. An empty line closes the edit. A line whose first
/// character after spaces is '+' is dispatched as a command; `page`, `p`, `page ` and
/// `p ` are not sent. Any other line is sent on the chat channel, and a '+' line that
/// is not one of those four is sent on the command channel. The local-lost link bit
/// skips the send and the close, after the command has already been dispatched. Escape
/// focuses the edit line when there is one, then closes. Any other key returns the
/// other-key call's full result.
///
/// @param dialog console dialog
/// @param event key event, code at offset 4
/// @param game seat, link flags and the local player
/// @param hooks edit text, close, command, send, focus and other-key calls
/// @return 1 in the low byte, keeping the bits above it from the call just made, or the
/// other-key call's full result
/// @quirk Enter, Escape and the link-bit return set only the low byte to 1.
int32_t console_handle_dialog_keys(
    ConsoleDialog& dialog,
    const ConsoleKeyEvent& event,
    ::oa::kingdoms::KingdomsGame& game,
    const DialogHooks& hooks
);

/// Joins tokens from index 1 with single spaces, parses the text as a unit mask and
/// applies it. A text that matches none of the three parses applies a zero mask.
///
/// @param tokens token source passed through to the count and word calls
/// @param add_flag first value passed on with the mask
/// @param on_screen second value passed on with the mask
/// @param names fallback text passed through to the word call
/// @param hooks token, parse and apply calls
void console_select_unit_mask(
    const void* tokens,
    int32_t add_flag,
    int32_t on_screen,
    const void* names,
    const SelectHooks& hooks
);

} // namespace oa::kingdoms::ui::console
