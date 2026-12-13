// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The in-game console dialog: open, close, bottom placement, keys, and the
// unit-mask selector.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"

#include <cstdint>
#include <string>

namespace oa::kingdoms::ui::console {

/// Console dialog. The height, the two send channels and the edit line are the fields
/// the key and placement routines read. The carried bytes stay with the dialog. `edit`
/// is the edit line's 32-bit reference, 0 for none; `edit_characters` resolves it.
#pragma pack(push, 1)

struct ConsoleDialog {
    uint8_t carried_head[0x10] = {};
    int32_t height = 0;
    uint8_t carried_mid[0x8d] = {};
    uint8_t command_channel = 0;
    uint8_t carried_after_command[9] = {};
    uint8_t chat_channel = 0;
    uint8_t carried_after_chat[9] = {};
    uint8_t editing = 0;
    oa_ref32 edit = 0;
};

#pragma pack(pop)

OA_ASSERT_OFFSET(ConsoleDialog, height, 0x10);
OA_ASSERT_OFFSET(ConsoleDialog, command_channel, 0xa1);
OA_ASSERT_OFFSET(ConsoleDialog, chat_channel, 0xab);
OA_ASSERT_OFFSET(ConsoleDialog, editing, 0xb5);
OA_ASSERT_OFFSET(ConsoleDialog, edit, 0xb6);

/// Key event. Only the code is read here; the same pointer is passed on for any other key.
#pragma pack(push, 1)

struct ConsoleKeyEvent {
    uint8_t carried[4] = {};
    int32_t code = 0;
};

#pragma pack(pop)

OA_ASSERT_OFFSET(ConsoleKeyEvent, code, 4);

/// Sixteen selection words. A parse that does not match leaves every word zero.
struct UnitMask {
    uint32_t word[16] = {};
};

OA_ASSERT_SIZE(UnitMask, 64);

/// Calls the dialog routines do not make themselves.
///
/// `construct_dialog` receives the fresh dialog and returns the pointer stored in the slot.
/// It must not release that storage. `finish_window` runs after the slot is stored, including
/// when the dialog pointer is null, and its result is the result of opening. `detach_dialog`
/// may clear the slot; the dialog is released only when the slot is still set afterwards.
/// `destroy_dialog_body` is called with flag 1 and must not release the storage.
/// `desktop_height` returns the full height value. `move_dialog` returns its full result;
/// placement keeps every bit of that result above the low byte and sets the low byte to 1.
/// `close_edit` returns its full result, and the key routine keeps every bit above the low
/// byte. `dispatch_command` receives the text after the leading '+' and the flag 1, and its
/// full result is kept the same way when the line is not sent. `send_line` receives the seat,
/// the address of the channel byte, the line, 4 and 0. `edit_characters` returns the
/// characters of the edit line `edit` names; a null result is an empty line. `focus_edit`
/// receives the dialog's `edit` reference. `other_key` returns its full result.
struct DialogHooks {
    void* context = nullptr;
    ConsoleDialog* (*construct_dialog)(void* context, ConsoleDialog* storage) = nullptr;
    int32_t (*finish_window)(void* context, ConsoleDialog* dialog) = nullptr;
    void (*detach_dialog)(void* context, ConsoleDialog* dialog) = nullptr;
    void (*destroy_dialog_body)(void* context, ConsoleDialog* dialog, int32_t flag) = nullptr;
    int32_t (*desktop_height)(void* context, ConsoleDialog* dialog) = nullptr;
    int32_t (*move_dialog)(void* context, ConsoleDialog* dialog, int32_t x, int32_t y) = nullptr;
    int32_t (*close_edit)(void* context, ConsoleDialog* dialog) = nullptr;
    int32_t (*dispatch_command)(void* context, const char* text, int32_t flag) = nullptr;
    void (*send_line)(
        void* context,
        ::oa::kingdoms::KingdomsPlayer* player,
        const uint8_t* channel,
        const char* text,
        int32_t kind,
        int32_t extra
    ) = nullptr;
    const char* (*edit_characters)(void* context, oa_ref32 edit) = nullptr;
    void (*focus_edit)(void* context, oa_ref32 edit) = nullptr;
    int32_t (*other_key)(void* context, ConsoleDialog* dialog, const ConsoleKeyEvent* event) =
        nullptr;
};

/// Calls the unit-mask selector does not make itself.
///
/// `token_count` is read again after every token. `append_token` adds one piece to the
/// builder. `token_word` returns the text of one token. `clear_mask` zeroes the sixteen
/// words. `builder_text` returns the builder's characters. `has_operator` is nonzero when
/// the text is an expression. `compile_expression` and `compile_name` return the sixteen
/// words to copy. `is_definition` and `is_category` are nonzero when that parse applies.
/// `apply_mask` always runs, with the mask and the two arguments the selector was given.
struct SelectHooks {
    void* context = nullptr;
    int32_t (*token_count)(void* context, const void* tokens) = nullptr;
    void (*append_token)(void* context, std::string& builder, const char* text) = nullptr;
    const char* (*token_word)(void* context, const void* tokens, int32_t index, const void* names) =
        nullptr;
    void (*clear_mask)(void* context, UnitMask& mask) = nullptr;
    const char* (*builder_text)(void* context, const std::string& builder) = nullptr;
    int32_t (*has_operator)(void* context, const char* text) = nullptr;
    const UnitMask* (*compile_expression)(void* context, const std::string& builder) = nullptr;
    int32_t (*is_definition)(void* context, const char* text) = nullptr;
    int32_t (*is_category)(void* context, const char* text) = nullptr;
    const UnitMask* (*compile_name)(void* context, const char* text) = nullptr;
    void (*apply_mask)(void* context, const UnitMask& mask, int32_t add_flag, int32_t on_screen) =
        nullptr;
};

/// Opens the console when `slot` is empty. An occupied slot is left as it is and the
/// finish call does not run. The storage is released by `console_destroy_dialog`.
///
/// @param slot dialog pointer, cleared when the console is closed
/// @param hooks construct and finish calls
/// @return the finish call's result when it runs; 0 when the slot was already set
/// @quirk The low byte is not forced. The finish call's full result is returned.
int32_t console_create_dialog(ConsoleDialog*& slot, const DialogHooks& hooks);

/// Detaches the dialog, runs its teardown with flag 1, releases the storage and clears
/// the slot. A slot already cleared by detach is not torn down and is not released here.
///
/// @param slot dialog pointer
/// @param hooks detach and teardown calls
void console_destroy_dialog(ConsoleDialog*& slot, const DialogHooks& hooks);

/// Moves the dialog to x = 0 and y = desktop height - 8 - the dialog height.
///
/// @param dialog dialog whose height is read
/// @param hooks desktop height and move calls
/// @return the move call's result with the low byte set to 1
/// @quirk Only the low byte is set to 1. A move result of 0x1c400 with height 20 and a
/// desktop height of 480 becomes 0x1c401, while the move itself is given y 452.
int32_t console_place_dialog_bottom(ConsoleDialog& dialog, const DialogHooks& hooks);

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
/// @param hooks close, command, send, focus and other-key calls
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
/// @param names name table passed through to the word call
/// @param hooks token, parse and apply calls
void console_select_unit_mask(
    const void* tokens,
    int32_t add_flag,
    int32_t on_screen,
    const void* names,
    const SelectHooks& hooks
);

} // namespace oa::kingdoms::ui::console
