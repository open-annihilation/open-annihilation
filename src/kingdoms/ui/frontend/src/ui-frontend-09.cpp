// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The interface scroll speed, Enter and Escape on a named child, and the
// reject dialogue opened for a late seat.

#include "oa/kingdoms/ui/frontend.hpp"

#include <algorithm>
#include <cstdint>
#include <new>

namespace oa::kingdoms::ui::frontend {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

constexpr int32_t k_scroll_speed_min = 1;
constexpr int32_t k_scroll_speed_max = 64;
constexpr int32_t k_enter_key = 13;
constexpr int32_t k_escape_key = 27;
constexpr int32_t k_child_kind = 0;
constexpr int32_t k_absent_id = -1;
constexpr uint8_t k_close = 1;
constexpr uint8_t k_droppable_status = 3;
constexpr uint32_t k_timeout_span = 30;
constexpr const char* k_reject_name = "RejectPlayer";
constexpr const char* k_reject_kind = "Dialog";

const char* child_name(const KingdomsStringObject& text, const EnterKeyHooks& hooks) {
    if (text.characters == 0)
        return "";
    return need(hooks.characters, "string characters")(hooks.context, text.characters);
}

void press_named(HelpDialog& dialog, const char* name, const EnterKeyHooks& hooks) {
    void* child =
        need(hooks.find_child, "find named child")(hooks.context, &dialog, name, k_child_kind);
    need(hooks.press_child, "press named child")(hooks.context, child);
}

uint8_t forward_key(HelpDialog& dialog, const EnterKeyEvent* event, const EnterKeyHooks& hooks) {
    return need(hooks.forward_key, "forward key")(hooks.context, &dialog, event);
}

} // namespace

namespace reject {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace reject

void ui_set_scroll_speed(messages::InterfaceSettings& options, int32_t value) noexcept {
    int32_t capped = value;
    if (value >= k_scroll_speed_max)
        capped = k_scroll_speed_max;
    if (capped <= k_scroll_speed_min)
        options.scroll_speed = k_scroll_speed_min;
    else if (value < k_scroll_speed_max)
        options.scroll_speed = value;
    else
        options.scroll_speed = k_scroll_speed_max;
}

uint8_t ui_activate_named_child_on_enter(
    HelpDialog& dialog, const EnterKeyEvent* event, const EnterKeyHooks& hooks
) noexcept {
    if (event == nullptr)
        return 0;
    if (event->code == k_enter_key) {
        if (dialog.help.enter.length == 0 || dialog.kept == 0)
            return forward_key(dialog, event, hooks);
        press_named(dialog, child_name(dialog.help.enter, hooks), hooks);
        return 1;
    }
    if (event->code != k_escape_key || dialog.help.escape.length == 0)
        return forward_key(dialog, event, hooks);
    press_named(dialog, child_name(dialog.help.escape, hooks), hooks);
    return 1;
}

void ui_open_reject_player(
    int32_t player_id, const RejectPlayerHooks& hooks, RejectDialogueState& state
) noexcept {
    void* lock = need(hooks.text_lock, "text lock")(hooks.context);
    need(hooks.text_acquire, "acquire text lock")(hooks.context, lock);
    KingdomsWindow* window =
        need(hooks.find_window, "find reject window")(hooks.context, k_reject_name, k_reject_kind);
    if (window != nullptr) {
        if (player_id == k_absent_id) {
            window->close = k_close;
        }
    } else if (player_id != k_absent_id) {
        const uint8_t slot = need(hooks.player_slot, "player slot")(hooks.context, player_id);
        if (slot != OA_KINGDOMS_PLAYER_COUNT) {
            state.dialogue.reset(new (std::nothrow) RejectDialogue);
            if (state.dialogue != nullptr) {
                need(hooks.open_dialogue, "open reject dialogue")(
                    hooks.context, state.dialogue.get(), player_id
                );
            }
        }
    }
    lock = need(hooks.text_lock, "text lock")(hooks.context);
    need(hooks.text_release, "release text lock")(hooks.context, lock);
}

void ui_open_reject_on_timeout(
    const KingdomsMatchSettings& settings,
    KingdomsGame& game,
    uint32_t& reject_clock,
    const RejectTimeoutHooks& clock,
    const RejectPlayerHooks& player,
    RejectDialogueState& state
) noexcept {
    if (settings.can_drop_player == 0)
        return;
    if ((game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0) {
        reject_clock = need(clock.scaled_clock, "scaled display clock")(clock.context);
        return;
    }
    const uint32_t now = need(clock.scaled_clock, "scaled display clock")(clock.context);
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const KingdomsPlayer& seated = game.players[seat];
        if (seated.occupied == 0)
            continue;
        if (seated.status != k_droppable_status)
            continue;
        const uint32_t sample = std::max(seated.clock_sample, reject_clock);
        const uint32_t gap = now - sample;
        const uint32_t limit = static_cast<uint32_t>(settings.multi_timeout_secs) * k_timeout_span;
        if (gap > limit) {
            ui_open_reject_player(static_cast<int32_t>(seated.directplay_id), player, state);
            return;
        }
    }
    ui_open_reject_player(k_absent_id, player, state);
}

} // namespace oa::kingdoms::ui::frontend
