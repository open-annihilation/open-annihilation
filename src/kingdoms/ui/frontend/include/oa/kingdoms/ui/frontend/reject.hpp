// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The interface scroll speed, Enter and Escape on a named child, and the
// reject dialogue opened for a late seat.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

/// A panel and the two help lines stored after it.
#pragma pack(push, 1)

struct HelpPrefix {
    KingdomsWindow window{};
    KingdomsStringObject enter{};
    KingdomsStringObject escape{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(HelpPrefix, 0x99);
OA_ASSERT_OFFSET(HelpPrefix, window, 0);
OA_ASSERT_OFFSET(HelpPrefix, enter, 0x79);
OA_ASSERT_OFFSET(HelpPrefix, escape, 0x89);

/// A dialog. The two bytes after the help lines choose the counters and
/// whether opening places the dialog. The brush follows them.
#pragma pack(push, 1)

struct HelpDialog {
    HelpPrefix help{};
    uint8_t count_when_open{};
    uint8_t place_when_open{};
    oa_ref32 brush{};
    uint8_t kept{};
    uint8_t dismiss_on_close{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(HelpDialog, 0xa1);
OA_ASSERT_OFFSET(HelpDialog, count_when_open, 0x99);
OA_ASSERT_OFFSET(HelpDialog, place_when_open, 0x9a);
OA_ASSERT_OFFSET(HelpDialog, brush, 0x9b);
OA_ASSERT_OFFSET(HelpDialog, kept, 0x9f);
OA_ASSERT_OFFSET(HelpDialog, dismiss_on_close, 0xa0);

/// Key delivered to a dialog. Only the code is read; the same pointer is
/// passed on for any other key.
#pragma pack(push, 1)

struct EnterKeyEvent {
    uint8_t carried[4] = {};
    int32_t code = 0;
};

#pragma pack(pop)

OA_ASSERT_OFFSET(EnterKeyEvent, code, 4);

/// Calls the Enter and Escape answer does not make itself.
///
/// An unset call ends the program and names the call. Finding the child and
/// forwarding the key are the screen runtime. Pressing the child is this
/// module and is not declared yet: it is the child's button down and up.
/// `find_child` is called with kind 0. A missing child is still pressed.
/// `press_child` returns nothing. `forward_key` returns the byte the caller
/// tests. `characters` is the screen runtime: it gives the characters a
/// nonzero string slot holds.
struct EnterKeyHooks {
    void* context = nullptr;
    const char* (*characters)(void* context, oa_ref32 slot) = nullptr;
    void* (*find_child)(void* context, HelpDialog* dialog, const char* name, int32_t kind) =
        nullptr;
    void (*press_child)(void* context, void* child) = nullptr;
    uint8_t (*forward_key)(void* context, HelpDialog* dialog, const EnterKeyEvent* event) = nullptr;
};

/// Storage handed to the reject dialogue. The dialogue builder writes the
/// fields; the bytes start clear.
#pragma pack(push, 1)

struct RejectDialogue {
    uint8_t bytes[0xa9] = {};
};

#pragma pack(pop)

OA_ASSERT_SIZE(RejectDialogue, 0xa9);

/// The match keeps the reject dialogue it last created. The dialogue stays
/// while its window is on screen, after its close byte is set too, and is
/// freed when the next one is created or when the state goes. One dialogue
/// is open at a time: the dialogue is created only when no RejectPlayer
/// window is on screen.
struct RejectDialogueState {
    std::unique_ptr<RejectDialogue> dialogue{};
};

/// Calls opening the reject dialogue does not make itself.
///
/// An unset call ends the program and names the call. The text lock, its
/// acquire and its release are the text module. The lock is taken, and
/// taken again before it is released. Finding the window is the screen
/// runtime: the name is RejectPlayer and the kind is Dialog. The player
/// slot is the network session over KingdomsPlayer. It returns the seat
/// index, and 10 when the id is not one of the ten seats. Only that byte
/// is the index. Opening the dialogue is the in-game menus.
struct RejectPlayerHooks {
    void* context = nullptr;
    void* (*text_lock)(void* context) = nullptr;
    void (*text_acquire)(void* context, void* lock) = nullptr;
    void (*text_release)(void* context, void* lock) = nullptr;
    KingdomsWindow* (*find_window)(void* context, const char* name, const char* kind) = nullptr;
    uint8_t (*player_slot)(void* context, int32_t player_id) = nullptr;
    void (*open_dialogue)(void* context, RejectDialogue* dialogue, int32_t player_id) = nullptr;
};

/// The scaled clock the timeout reads. An unset call ends the program and
/// names the call. The video module binds it. The value is a count, and the
/// gap between two counts is compared unsigned.
struct RejectTimeoutHooks {
    void* context = nullptr;
    uint32_t (*scaled_clock)(void* context) = nullptr;
};

namespace reject {

/// Names of this group that have no body yet.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace reject

/// Stores the interface scroll speed, kept from 1 to 64.
///
/// The comparison is signed. A speed below 1 is stored as 1. A speed above
/// 64 is stored as 64.
///
/// @param options Interface options. `scroll_speed` is the field that is written.
/// @param value Speed just read. The options menu passes its slider plus one.
void ui_set_scroll_speed(messages::InterfaceSettings& options, int32_t value) noexcept;

/// Answers Enter and Escape by pressing the child whose name the dialog holds.
///
/// Enter presses when the Enter name's length is not 0 and `kept` is set.
/// Escape presses when the Escape name's length is not 0, and does not read
/// `kept`. The child is pressed even when it is missing. The answer is 1
/// after a press, the forwarded byte for any other key, and 0 when no key
/// was delivered.
///
/// @param dialog Dialog that holds the Enter name, the Escape name and `kept`.
/// @param event Key event, or null when none was delivered.
/// @param hooks Find, press and forward.
/// @return 1 after a press, the forwarded byte, or 0.
[[nodiscard]] uint8_t ui_activate_named_child_on_enter(
    HelpDialog& dialog, const EnterKeyEvent* event, const EnterKeyHooks& hooks
) noexcept;

/// Opens the reject dialogue for a network id, or closes the dialogue that
/// is already open when the id is absent.
///
/// The text lock is held across the work and taken again before it is
/// released. An absent id with the RejectPlayer window already open sets
/// that window's close byte, and the dialogue closes; its storage stays with
/// `state` until the next dialogue is created. An absent id with no
/// window does nothing else. Any other id, when that window is not open and
/// the seat index is not 10, frees the dialogue created before, creates one
/// dialogue and opens it for that id. An allocation that returns nothing
/// leaves the dialogue unopened.
///
/// @param player_id Network id, or -1 when the id is absent.
/// @param hooks Lock, window, seat and dialogue.
/// @param state Owner of the open dialogue.
void ui_open_reject_player(
    int32_t player_id, const RejectPlayerHooks& hooks, RejectDialogueState& state
) noexcept;

/// Opens the reject dialogue when a seated player has been quiet past the
/// multiplayer timeout.
///
/// Nothing happens when players cannot be dropped. While the pause bit is
/// set, the scaled clock is stored and the seats are not walked. Otherwise
/// the clock is read once. Each of the ten seats is considered in order when
/// it is occupied and its status is 3. A status above 3 is not late. The
/// sample is the later of the seat's clock and the stored clock, compared as
/// unsigned values. When the unsigned gap from that sample to now is greater
/// than the timeout in seconds times 30, wrapping at 32 bits, the dialogue
/// opens for that seat's network id and the walk stops. When no seat is
/// late, the dialogue opens for the absent id, which closes it when it is
/// already on screen.
///
/// @param settings Match settings. `can_drop_player` and the timeout are read.
/// @param game Match. The pause bit and the ten seats are read.
/// @param reject_clock Clock stored while the match is paused, and the floor
///   under each seat's own clock sample.
/// @param clock Scaled clock.
/// @param player Hooks used to open the dialogue.
/// @param state Owner of the open dialogue.
void ui_open_reject_on_timeout(
    const oa::kingdoms::KingdomsMatchSettings& settings,
    oa::kingdoms::KingdomsGame& game,
    uint32_t& reject_clock,
    const RejectTimeoutHooks& clock,
    const RejectPlayerHooks& player,
    RejectDialogueState& state
) noexcept;

} // namespace oa::kingdoms::ui::frontend
