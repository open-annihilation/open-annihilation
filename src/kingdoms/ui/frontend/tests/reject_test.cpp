// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The interface scroll speed, Enter and Escape on a named child, and the
// reject dialogue opened for a late seat.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/frontend/tests/cases/reject_test.txt"
};
} // namespace

enum SetScrollSpeedBuffer : int8_t { set_scroll_speed_options };

struct SetScrollSpeedCase {
    const char* name{};
    oa::test::Ref options_ref{};
    int32_t value{};
    /// Index into set_scroll_speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_scroll_speed_cases =
    reference_file.cases<SetScrollSpeedCase, 11>("set_scroll_speed");
inline const auto& set_scroll_speed_changes = reference_file.changes<11>("set_scroll_speed");

enum ActivateNamedChildBuffer : int8_t {
    activate_named_child_dialog,
    activate_named_child_event,
    activate_named_child_names,
    activate_named_child_child
};

struct ActivateNamedChildCase {
    const char* name{};
    oa::test::Ref dialog_ref{};
    oa::test::Ref key_event{};
    oa::test::Ref dialog_enter_characters{};
    int32_t dialog_enter_length{};
    oa::test::Ref dialog_escape_characters{};
    int32_t dialog_escape_length{};
    uint8_t dialog_kept{};
    int32_t event_code{};
    uint8_t result{};
    /// Index into activate_named_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ActivateNamedChildCalled : uint8_t {
    activate_named_child_calls_find_child,
    activate_named_child_calls_press_child,
    activate_named_child_calls_forward_key
};

using ActivateNamedChildCall = oa::test::Call<ActivateNamedChildCalled, 3>;

inline const auto& activate_named_child_cases =
    reference_file.cases<ActivateNamedChildCase, 10>("activate_named_child");
inline const auto& activate_named_child_calls =
    reference_file.calls<ActivateNamedChildCalled, 3, 13>("activate_named_child");

enum OpenRejectPlayerBuffer : int8_t {
    open_reject_player_window,
    open_reject_player_lock,
    open_reject_player_dialogue
};

struct OpenRejectPlayerCase {
    const char* name{};
    int32_t player_id{};
    uint8_t window_close{};
    /// Index into open_reject_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_reject_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenRejectPlayerCalled : uint8_t {
    open_reject_player_calls_text_lock,
    open_reject_player_calls_text_acquire,
    open_reject_player_calls_text_release,
    open_reject_player_calls_find_window,
    open_reject_player_calls_player_slot,
    open_reject_player_calls_allocate,
    open_reject_player_calls_open_dialogue
};

using OpenRejectPlayerCall = oa::test::Call<OpenRejectPlayerCalled, 2>;

inline const auto& open_reject_player_cases =
    reference_file.cases<OpenRejectPlayerCase, 10>("open_reject_player");
inline const auto& open_reject_player_changes = reference_file.changes<1>("open_reject_player");
inline const auto& open_reject_player_calls =
    reference_file.calls<OpenRejectPlayerCalled, 2, 64>("open_reject_player");

enum OpenRejectOnTimeoutBuffer : int8_t {
    open_reject_on_timeout_services,
    open_reject_on_timeout_settings,
    open_reject_on_timeout_game
};

struct OpenRejectOnTimeoutCase {
    const char* name{};
    oa::test::Ref services_settings{};
    int32_t settings_multi_timeout_secs{};
    uint8_t settings_can_drop_player{};
    uint16_t game_pause_bit{};
    uint32_t game_seat0_occupied{};
    uint32_t game_seat0_id{};
    uint32_t game_seat0_clock{};
    uint8_t game_seat0_status{};
    uint32_t game_seat1_occupied{};
    uint32_t game_seat1_id{};
    uint32_t game_seat1_clock{};
    uint8_t game_seat1_status{};
    uint32_t game_seat9_occupied{};
    uint32_t game_seat9_id{};
    uint32_t game_seat9_clock{};
    uint8_t game_seat9_status{};
    uint32_t game_seat10_occupied{};
    uint32_t game_seat10_id{};
    uint32_t game_seat10_clock{};
    uint8_t game_seat10_status{};
    bool reject_clock_written{};
    uint32_t reject_clock_after{};
    /// Index into open_reject_on_timeout_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenRejectOnTimeoutCalled : uint8_t {
    open_reject_on_timeout_calls_scaled_clock,
    open_reject_on_timeout_calls_open_reject
};

using OpenRejectOnTimeoutCall = oa::test::Call<OpenRejectOnTimeoutCalled, 1>;

inline const auto& open_reject_on_timeout_cases =
    reference_file.cases<OpenRejectOnTimeoutCase, 19>("open_reject_on_timeout");
inline const auto& open_reject_on_timeout_calls =
    reference_file.calls<OpenRejectOnTimeoutCalled, 1, 33>("open_reject_on_timeout");

namespace {

const char* g_case = "";

#define CASE_CHECK(condition)                                                                      \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "case %s\n", g_case);                                             \
            OA_CHECK(condition);                                                                   \
        }                                                                                          \
    } while (false)

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::ui::frontend::EnterKeyEvent;
using oa::kingdoms::ui::frontend::EnterKeyHooks;
using oa::kingdoms::ui::frontend::HelpDialog;
using oa::kingdoms::ui::frontend::RejectDialogue;
using oa::kingdoms::ui::frontend::RejectDialogueState;
using oa::kingdoms::ui::frontend::RejectPlayerHooks;
using oa::kingdoms::ui::frontend::RejectTimeoutHooks;
using oa::kingdoms::ui::frontend::messages::InterfaceSettings;
using oa::kingdoms::ui::frontend::ui_activate_named_child_on_enter;
using oa::kingdoms::ui::frontend::ui_open_reject_on_timeout;
using oa::kingdoms::ui::frontend::ui_open_reject_player;
using oa::kingdoms::ui::frontend::ui_set_scroll_speed;

void check_scroll() {
    for (const SetScrollSpeedCase& item : set_scroll_speed_cases) {
        g_case = item.name;
        InterfaceSettings options{};
        ui_set_scroll_speed(options, item.value);
        uint8_t expect[sizeof options] = {};
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const oa::test::Change& change = set_scroll_speed_changes[item.first_change + index];
            CASE_CHECK(change.buffer == set_scroll_speed_options);
            CASE_CHECK(change.offset < sizeof expect);
            if (change.offset < sizeof expect)
                expect[change.offset] = change.value;
        }
        CASE_CHECK(std::memcmp(&options, expect, sizeof options) == 0);
    }
}

/// Names a case's string slots resolve to. A slot is the offset into this
/// page plus one, so slot 0 stays the empty name.
char* name_page() {
    static char page[32];
    return page;
}

oa_ref32 character_ref(const oa::test::Ref& ref, char* names) {
    if (ref.buffer < 0)
        return 0;
    CASE_CHECK(ref.buffer == activate_named_child_names);
    (void)names;
    return static_cast<oa_ref32>(ref.offset + 1);
}

struct EnterProbe {
    const ActivateNamedChildCall* calls = nullptr;
    uint32_t count = 0;
    uint32_t index = 0;
    HelpDialog* dialog = nullptr;
    const EnterKeyEvent* event = nullptr;
    char* names = nullptr;
    void* child = nullptr;
};

const ActivateNamedChildCall* next_enter(EnterProbe* probe, ActivateNamedChildCalled kind) {
    CASE_CHECK(probe->index < probe->count);
    if (probe->index >= probe->count)
        return nullptr;
    const ActivateNamedChildCall* call = &probe->calls[probe->index++];
    CASE_CHECK(call->called == kind);
    return call;
}

const char* enter_characters(void* context, oa_ref32 slot) {
    auto* probe = static_cast<EnterProbe*>(context);
    CASE_CHECK(slot >= 1 && slot <= 32);
    return probe->names + (slot - 1);
}

void* enter_find(void* context, HelpDialog* dialog, const char* name, int32_t kind) {
    auto* probe = static_cast<EnterProbe*>(context);
    const ActivateNamedChildCall* call = next_enter(probe, activate_named_child_calls_find_child);
    if (call == nullptr)
        return nullptr;
    CASE_CHECK(call->argument_count == 3);
    CASE_CHECK(call->arguments[0].buffer == activate_named_child_dialog);
    CASE_CHECK(dialog == probe->dialog);
    const oa::test::Ref& name_ref = call->arguments[1];
    CASE_CHECK(name_ref.buffer == activate_named_child_names);
    CASE_CHECK(name == probe->names + name_ref.offset);
    CASE_CHECK(call->arguments[2].buffer == -1);
    CASE_CHECK(static_cast<int64_t>(kind) == call->arguments[2].offset);
    if (call->result.buffer < 0) {
        CASE_CHECK(call->result.offset == 0);
        return nullptr;
    }
    CASE_CHECK(call->result.buffer == activate_named_child_child);
    return probe->child;
}

void enter_press(void* context, void* child) {
    auto* probe = static_cast<EnterProbe*>(context);
    const ActivateNamedChildCall* call = next_enter(probe, activate_named_child_calls_press_child);
    if (call == nullptr)
        return;
    CASE_CHECK(call->argument_count == 1);
    if (call->arguments[0].buffer < 0) {
        CASE_CHECK(call->arguments[0].offset == 0);
        CASE_CHECK(child == nullptr);
    } else {
        CASE_CHECK(call->arguments[0].buffer == activate_named_child_child);
        CASE_CHECK(child == probe->child);
    }
}

uint8_t enter_forward(void* context, HelpDialog* dialog, const EnterKeyEvent* event) {
    auto* probe = static_cast<EnterProbe*>(context);
    const ActivateNamedChildCall* call = next_enter(probe, activate_named_child_calls_forward_key);
    if (call == nullptr)
        return 0;
    CASE_CHECK(call->argument_count == 2);
    CASE_CHECK(call->arguments[0].buffer == activate_named_child_dialog);
    CASE_CHECK(dialog == probe->dialog);
    CASE_CHECK(call->arguments[1].buffer == activate_named_child_event);
    CASE_CHECK(event == probe->event);
    return static_cast<uint8_t>(call->result.offset);
}

void check_enter() {
    char* names = name_page();
    CASE_CHECK(names != nullptr);
    if (names == nullptr)
        return;
    std::memcpy(names, "OK", 3);
    names[8] = 'X';
    names[9] = '\0';
    std::memcpy(names + 16, "Cancel", 7);
    for (const ActivateNamedChildCase& item : activate_named_child_cases) {
        g_case = item.name;
        unsigned char child_bytes[16] = {};
        HelpDialog dialog{};
        dialog.help.enter.length = static_cast<uint32_t>(item.dialog_enter_length);
        dialog.help.escape.length = static_cast<uint32_t>(item.dialog_escape_length);
        dialog.help.enter.characters = character_ref(item.dialog_enter_characters, names);
        dialog.help.escape.characters = character_ref(item.dialog_escape_characters, names);
        dialog.kept = item.dialog_kept;
        EnterKeyEvent event{};
        event.code = item.event_code;
        const EnterKeyEvent* event_ptr = item.key_event.buffer < 0 ? nullptr : &event;
        EnterProbe probe;
        probe.calls = activate_named_child_calls + item.first_call;
        probe.count = item.call_count;
        probe.dialog = &dialog;
        probe.event = event_ptr;
        probe.names = names;
        probe.child = child_bytes;
        EnterKeyHooks hooks;
        hooks.context = &probe;
        hooks.characters = enter_characters;
        hooks.find_child = enter_find;
        hooks.press_child = enter_press;
        hooks.forward_key = enter_forward;
        const uint8_t got = ui_activate_named_child_on_enter(dialog, event_ptr, hooks);
        CASE_CHECK(got == item.result);
        CASE_CHECK(probe.index == item.call_count);
    }
}

struct RejectProbe {
    const OpenRejectPlayerCall* calls = nullptr;
    uint32_t count = 0;
    uint32_t index = 0;
    KingdomsWindow* window = nullptr;
    void* lock = nullptr;
    RejectDialogueState* state = nullptr;
};

const OpenRejectPlayerCall* next_reject(RejectProbe* probe, OpenRejectPlayerCalled kind) {
    while (probe->index < probe->count &&
           probe->calls[probe->index].called == open_reject_player_calls_allocate)
        ++probe->index;
    CASE_CHECK(probe->index < probe->count);
    if (probe->index >= probe->count)
        return nullptr;
    const OpenRejectPlayerCall* call = &probe->calls[probe->index++];
    CASE_CHECK(call->called == kind);
    return call;
}

void* reject_lock(void* context) {
    auto* probe = static_cast<RejectProbe*>(context);
    const OpenRejectPlayerCall* call = next_reject(probe, open_reject_player_calls_text_lock);
    if (call == nullptr)
        return nullptr;
    CASE_CHECK(call->argument_count == 0);
    CASE_CHECK(call->result.buffer == open_reject_player_lock);
    return probe->lock;
}

void reject_acquire(void* context, void* lock) {
    auto* probe = static_cast<RejectProbe*>(context);
    const OpenRejectPlayerCall* call = next_reject(probe, open_reject_player_calls_text_acquire);
    if (call == nullptr)
        return;
    CASE_CHECK(call->argument_count == 2);
    CASE_CHECK(call->arguments[0].buffer == open_reject_player_lock);
    CASE_CHECK(lock == probe->lock);
}

void reject_release(void* context, void* lock) {
    auto* probe = static_cast<RejectProbe*>(context);
    const OpenRejectPlayerCall* call = next_reject(probe, open_reject_player_calls_text_release);
    if (call == nullptr)
        return;
    CASE_CHECK(call->argument_count == 2);
    CASE_CHECK(call->arguments[0].buffer == open_reject_player_lock);
    CASE_CHECK(lock == probe->lock);
}

KingdomsWindow* reject_find(void* context, const char* name, const char* kind) {
    auto* probe = static_cast<RejectProbe*>(context);
    const OpenRejectPlayerCall* call = next_reject(probe, open_reject_player_calls_find_window);
    if (call == nullptr)
        return nullptr;
    CASE_CHECK(call->argument_count == 2);
    CASE_CHECK(call->arguments[0].buffer == -3);
    CASE_CHECK(call->arguments[1].buffer == -3);
    CASE_CHECK(std::strcmp(name, "RejectPlayer") == 0);
    CASE_CHECK(std::strcmp(kind, "Dialog") == 0);
    if (call->result.buffer == open_reject_player_window)
        return probe->window;
    CASE_CHECK(call->result.buffer < 0);
    return nullptr;
}

uint8_t reject_slot(void* context, int32_t player_id) {
    auto* probe = static_cast<RejectProbe*>(context);
    const OpenRejectPlayerCall* call = next_reject(probe, open_reject_player_calls_player_slot);
    if (call == nullptr)
        return 0;
    CASE_CHECK(call->argument_count == 1);
    CASE_CHECK(call->arguments[0].buffer == -1);
    CASE_CHECK(static_cast<int64_t>(static_cast<uint32_t>(player_id)) == call->arguments[0].offset);
    return static_cast<uint8_t>(call->result.offset);
}

void reject_open(void* context, RejectDialogue* dialogue, int32_t player_id) {
    auto* probe = static_cast<RejectProbe*>(context);
    const OpenRejectPlayerCall* call = next_reject(probe, open_reject_player_calls_open_dialogue);
    if (call == nullptr)
        return;
    CASE_CHECK(call->argument_count == 2);
    CASE_CHECK(call->arguments[0].buffer == open_reject_player_dialogue);
    CASE_CHECK(probe->state != nullptr && dialogue == probe->state->dialogue.get());
    CASE_CHECK(call->arguments[1].buffer == -1);
    CASE_CHECK(static_cast<int64_t>(static_cast<uint32_t>(player_id)) == call->arguments[1].offset);
}

void check_reject() {
    for (const OpenRejectPlayerCase& item : open_reject_player_cases) {
        g_case = item.name;
        uint32_t allocations = 0;
        const OpenRejectPlayerCall* calls = open_reject_player_calls + item.first_call;
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const OpenRejectPlayerCall& call = calls[index];
            if (call.called != open_reject_player_calls_allocate)
                continue;
            ++allocations;
            CASE_CHECK(allocations == 1);
            CASE_CHECK(call.argument_count == 1);
            CASE_CHECK(call.arguments[0].buffer == -1);
            CASE_CHECK(call.arguments[0].offset == 0xa9);
            CASE_CHECK(call.result.buffer == open_reject_player_dialogue);
        }
        KingdomsWindow window{};
        window.close = item.window_close;
        int lock_token = 0;
        RejectDialogueState state;
        RejectProbe probe;
        probe.calls = calls;
        probe.count = item.call_count;
        probe.window = &window;
        probe.lock = &lock_token;
        probe.state = &state;
        RejectPlayerHooks hooks;
        hooks.context = &probe;
        hooks.text_lock = reject_lock;
        hooks.text_acquire = reject_acquire;
        hooks.text_release = reject_release;
        hooks.find_window = reject_find;
        hooks.player_slot = reject_slot;
        hooks.open_dialogue = reject_open;
        ui_open_reject_player(item.player_id, hooks, state);
        while (probe.index < probe.count &&
               probe.calls[probe.index].called == open_reject_player_calls_allocate)
            ++probe.index;
        CASE_CHECK(probe.index == probe.count);
        if (allocations == 1)
            CASE_CHECK(state.dialogue != nullptr);
        else
            CASE_CHECK(state.dialogue == nullptr);
        uint8_t expect[sizeof window];
        std::memset(expect, 0, sizeof expect);
        expect[offsetof(KingdomsWindow, close)] = item.window_close;
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const oa::test::Change& change = open_reject_player_changes[item.first_change + index];
            CASE_CHECK(change.buffer == open_reject_player_window);
            CASE_CHECK(change.offset < sizeof expect);
            if (change.offset < sizeof expect)
                expect[change.offset] = change.value;
        }
        CASE_CHECK(std::memcmp(&window, expect, sizeof window) == 0);
    }
}

struct ReopenProbe {
    int step = 0;
    KingdomsWindow* window = nullptr;
    RejectDialogue* opened[2] = {};
    int opens = 0;
};

void* reopen_lock(void*) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(1));
}

void reopen_touch(void*, void*) {
}

KingdomsWindow* reopen_find(void* context, const char* name, const char* kind) {
    auto* probe = static_cast<ReopenProbe*>(context);
    CASE_CHECK(std::strcmp(name, "RejectPlayer") == 0);
    CASE_CHECK(std::strcmp(kind, "Dialog") == 0);
    if (probe->step == 1)
        return probe->window;
    return nullptr;
}

uint8_t reopen_slot(void*, int32_t) {
    return 0;
}

void reopen_open(void* context, RejectDialogue* dialogue, int32_t player_id) {
    auto* probe = static_cast<ReopenProbe*>(context);
    CASE_CHECK(player_id == 5);
    CASE_CHECK(probe->opens < 2);
    if (probe->opens < 2)
        probe->opened[probe->opens] = dialogue;
    ++probe->opens;
}

void check_dialogue_opens_again() {
    g_case = "the dialogue opens, closes, and opens again";
    KingdomsWindow window{};
    ReopenProbe probe;
    probe.window = &window;
    RejectPlayerHooks hooks;
    hooks.context = &probe;
    hooks.text_lock = reopen_lock;
    hooks.text_acquire = reopen_touch;
    hooks.text_release = reopen_touch;
    hooks.find_window = reopen_find;
    hooks.player_slot = reopen_slot;
    hooks.open_dialogue = reopen_open;
    RejectDialogueState state;
    probe.step = 0;
    ui_open_reject_player(5, hooks, state);
    CASE_CHECK(state.dialogue != nullptr);
    CASE_CHECK(probe.opens == 1);
    CASE_CHECK(probe.opened[0] == state.dialogue.get());
    state.dialogue->bytes[0] = 0x5a;
    probe.step = 1;
    ui_open_reject_player(-1, hooks, state);
    CASE_CHECK(window.close == 1);
    CASE_CHECK(state.dialogue.get() == probe.opened[0]);
    CASE_CHECK(state.dialogue->bytes[0] == 0x5a);
    probe.step = 2;
    ui_open_reject_player(5, hooks, state);
    CASE_CHECK(state.dialogue != nullptr);
    CASE_CHECK(probe.opens == 2);
    CASE_CHECK(probe.opened[1] == state.dialogue.get());
    CASE_CHECK(probe.opened[1] != probe.opened[0]);
    CASE_CHECK(state.dialogue->bytes[0] == 0);
}

struct TimeoutProbe {
    const OpenRejectOnTimeoutCall* calls = nullptr;
    uint32_t count = 0;
    uint32_t clocks[4] = {};
    uint32_t clock_count = 0;
    uint32_t lock_gets = 0;
    void* lock = nullptr;
    int32_t slots[4] = {};
    uint32_t slot_count = 0;
    int32_t opened[4] = {};
    uint32_t open_count = 0;
    RejectDialogueState* state = nullptr;
};

uint32_t timeout_clock(void* context) {
    auto* probe = static_cast<TimeoutProbe*>(context);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < probe->count; ++index) {
        if (probe->calls[index].called != open_reject_on_timeout_calls_scaled_clock)
            continue;
        if (seen == probe->clock_count) {
            const uint32_t value = static_cast<uint32_t>(probe->calls[index].result.offset);
            probe->clocks[probe->clock_count++] = value;
            return value;
        }
        ++seen;
    }
    CASE_CHECK(seen < probe->count);
    return 0;
}

void* timeout_lock(void* context) {
    auto* probe = static_cast<TimeoutProbe*>(context);
    ++probe->lock_gets;
    return probe->lock;
}

void timeout_acquire(void* context, void* lock) {
    auto* probe = static_cast<TimeoutProbe*>(context);
    CASE_CHECK(lock == probe->lock);
}

void timeout_release(void* context, void* lock) {
    auto* probe = static_cast<TimeoutProbe*>(context);
    CASE_CHECK(lock == probe->lock);
}

KingdomsWindow* timeout_find(void*, const char*, const char*) {
    return nullptr;
}

uint8_t timeout_slot(void* context, int32_t player_id) {
    auto* probe = static_cast<TimeoutProbe*>(context);
    CASE_CHECK(probe->slot_count < 4);
    probe->slots[probe->slot_count++] = player_id;
    return 0;
}

void timeout_open(void* context, RejectDialogue* dialogue, int32_t player_id) {
    auto* probe = static_cast<TimeoutProbe*>(context);
    CASE_CHECK(probe->state != nullptr && dialogue == probe->state->dialogue.get());
    CASE_CHECK(probe->open_count < 4);
    probe->opened[probe->open_count++] = player_id;
}

void set_seat(
    KingdomsGame& game, int index, uint32_t occupied, uint32_t id, uint32_t clock, uint8_t status
) {
    KingdomsPlayer& player = game.players[index];
    player.occupied = occupied;
    player.directplay_id = id;
    player.clock_sample = clock;
    player.status = status;
}

uint32_t starting_clock(const char* name) {
    struct ClockStart {
        const char* name;
        uint32_t clock;
    };

    static constexpr ClockStart clocks[] = {
        {"dropping off does nothing", 1000},
        {"any nonzero drop flag is on", 1000},
        {"pause stores the clock and does not scan", 1000},
        {"pause is only the low bit", 0},
        {"pause bit among other bits", 1000},
        {"a quiet seat asks to close", 0},
        {"gap equal to the limit does not open", 0},
        {"one past the limit opens that seat", 0},
        {"the stored clock raises an older sample", 80},
        {"the stored clock does not lower a newer sample", 10},
        {"an unsigned sample stays above a small stored clock", 1},
        {"a status above three is skipped", 0},
        {"status other than three is skipped", 0},
        {"an empty seat is skipped", 0},
        {"the first late seat wins", 0},
        {"a later seat is reached when the first is quiet", 0},
        {"the tenth seat is the last one scanned", 0},
        {"the eleventh seat is not scanned", 0},
        {"a negative timeout wraps the thirtyfold limit", 0},
    };
    for (const ClockStart& entry : clocks) {
        if (std::strcmp(entry.name, name) == 0)
            return entry.clock;
    }
    CASE_CHECK(false);
    return 0;
}

void check_timeout() {
    for (const OpenRejectOnTimeoutCase& item : open_reject_on_timeout_cases) {
        g_case = item.name;
        auto game = std::make_unique<KingdomsGame>();
        game->pause_bit = item.game_pause_bit;
        set_seat(
            *game,
            0,
            item.game_seat0_occupied,
            item.game_seat0_id,
            item.game_seat0_clock,
            item.game_seat0_status
        );
        set_seat(
            *game,
            1,
            item.game_seat1_occupied,
            item.game_seat1_id,
            item.game_seat1_clock,
            item.game_seat1_status
        );
        set_seat(
            *game,
            9,
            item.game_seat9_occupied,
            item.game_seat9_id,
            item.game_seat9_clock,
            item.game_seat9_status
        );
        set_seat(
            *game,
            10,
            item.game_seat10_occupied,
            item.game_seat10_id,
            item.game_seat10_clock,
            item.game_seat10_status
        );
        KingdomsMatchSettings settings{};
        settings.multi_timeout_secs = item.settings_multi_timeout_secs;
        settings.can_drop_player = item.settings_can_drop_player;
        const uint32_t initial = starting_clock(item.name);
        uint32_t reject_clock = initial;
        int lock_token = 0;
        RejectDialogueState state;
        TimeoutProbe probe;
        probe.calls = open_reject_on_timeout_calls + item.first_call;
        probe.count = item.call_count;
        probe.lock = &lock_token;
        probe.state = &state;
        RejectTimeoutHooks clocks;
        clocks.context = &probe;
        clocks.scaled_clock = timeout_clock;
        RejectPlayerHooks players;
        players.context = &probe;
        players.text_lock = timeout_lock;
        players.text_acquire = timeout_acquire;
        players.text_release = timeout_release;
        players.find_window = timeout_find;
        players.player_slot = timeout_slot;
        players.open_dialogue = timeout_open;
        ui_open_reject_on_timeout(settings, *game, reject_clock, clocks, players, state);
        if (item.reject_clock_written)
            CASE_CHECK(reject_clock == item.reject_clock_after);
        else
            CASE_CHECK(reject_clock == initial);
        uint32_t recorded_clocks = 0;
        uint32_t recorded_opens = 0;
        int32_t open_id = 0;
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const OpenRejectOnTimeoutCall& call = probe.calls[index];
            if (call.called == open_reject_on_timeout_calls_scaled_clock) {
                CASE_CHECK(recorded_clocks < probe.clock_count);
                if (recorded_clocks < probe.clock_count) {
                    CASE_CHECK(
                        probe.clocks[recorded_clocks] == static_cast<uint32_t>(call.result.offset)
                    );
                }
                ++recorded_clocks;
            } else {
                CASE_CHECK(call.called == open_reject_on_timeout_calls_open_reject);
                CASE_CHECK(call.argument_count == 1);
                CASE_CHECK(call.arguments[0].buffer == -1);
                open_id = static_cast<int32_t>(static_cast<uint32_t>(call.arguments[0].offset));
                ++recorded_opens;
            }
        }
        CASE_CHECK(recorded_clocks == probe.clock_count);
        if (recorded_opens == 0) {
            CASE_CHECK(probe.lock_gets == 0);
            CASE_CHECK(probe.slot_count == 0);
            CASE_CHECK(probe.open_count == 0);
        } else {
            CASE_CHECK(recorded_opens == 1);
            CASE_CHECK(probe.lock_gets == 2);
            if (open_id == -1) {
                CASE_CHECK(probe.slot_count == 0);
                CASE_CHECK(probe.open_count == 0);
            } else {
                CASE_CHECK(probe.slot_count == 1);
                CASE_CHECK(probe.slots[0] == open_id);
                CASE_CHECK(probe.open_count == 1);
                CASE_CHECK(probe.opened[0] == open_id);
            }
        }
    }
}

void abort_player_slot() {
    RejectPlayerHooks hooks;
    hooks.text_lock = [](void*) -> void* {
        return reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    };
    hooks.text_acquire = [](void*, void*) {};
    hooks.find_window = [](void*, const char*, const char*) -> KingdomsWindow* { return nullptr; };
    RejectDialogueState state;
    ui_open_reject_player(5, hooks, state);
}

void abort_find_child() {
    HelpDialog dialog{};
    dialog.help.enter.length = 2;
    dialog.kept = 1;
    EnterKeyEvent event{};
    event.code = 13;
    EnterKeyHooks hooks;
    (void)ui_activate_named_child_on_enter(dialog, &event, hooks);
}

void abort_clock() {
    KingdomsMatchSettings settings{};
    settings.can_drop_player = 1;
    auto game = std::make_unique<KingdomsGame>();
    uint32_t clock = 0;
    RejectTimeoutHooks clocks;
    RejectPlayerHooks players;
    RejectDialogueState state;
    ui_open_reject_on_timeout(settings, *game, clock, clocks, players, state);
}

void abort_characters() {
    HelpDialog dialog{};
    dialog.help.enter.length = 2;
    dialog.help.enter.characters = 1;
    dialog.kept = 1;
    EnterKeyEvent event{};
    event.code = 13;
    EnterKeyHooks hooks;
    (void)ui_activate_named_child_on_enter(dialog, &event, hooks);
}

void check_unset_calls_end() {
    oa::test::expect_not_implemented("player slot", abort_player_slot);
    oa::test::expect_not_implemented("find named child", abort_find_child);
    oa::test::expect_not_implemented("string characters", abort_characters);
    oa::test::expect_not_implemented("scaled display clock", abort_clock);
}

void check_records_start_clear() {
    const InterfaceSettings options;
    OA_CHECK(options.scroll_speed == 0);
    const HelpDialog dialog;
    OA_CHECK(dialog.kept == 0);
    OA_CHECK(dialog.help.enter.length == 0);
    OA_CHECK(dialog.help.escape.length == 0);
    OA_CHECK(dialog.help.enter.characters == 0);
    OA_CHECK(dialog.help.escape.characters == 0);
    const EnterKeyEvent event;
    OA_CHECK(event.code == 0);
    const KingdomsWindow window{};
    OA_CHECK(window.close == 0);
    const RejectDialogueState state;
    OA_CHECK(state.dialogue == nullptr);
}

} // namespace

int main() {
    check_records_start_clear();
    check_scroll();
    check_enter();
    check_reject();
    check_dialogue_opens_again();
    check_timeout();
    check_unset_calls_end();
    return oa::test::check_exit_status();
}
