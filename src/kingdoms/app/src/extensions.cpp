// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' extension list. While Kingdoms is not running the combined
// table's hooks are null, so no extension is called. While it is running the
// hooks follow the rules in extension.hpp.

#include "oa/kingdoms/app/extension.hpp"

#include "oa/kingdoms/app/hook_call.hpp"

#include "oa/platform/allocator.hpp"
#include "oa/platform/system.hpp"

#include <chrono>
#include <cstring>
#include <new>
#include <vector>

namespace oa::kingdoms::app {

namespace {

struct Item {
    const char* name{};
    oa::app::ExtensionSlot<Extension> slot{};
};

struct ListState {
    std::vector<Item> items{};
    Extension combined{};
    bool running{false};
};

ListState& state_of(void* context) {
    return *static_cast<ListState*>(context);
}

void install(ListState& state) {
    state.combined.context = &state;
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::honours_option,
        [](void* context, const char* option) {
            return oa::app::first_extension_to_take(
                state_of(context).items, &Item::slot, &Extension::honours_option, option
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::run_paths,
        [](void* context, const RunPaths& paths) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::run_paths, paths
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items, &Item::slot, state.combined, &Extension::network_available, [](void* context) {
            return oa::app::first_extension_to_take(
                state_of(context).items, &Item::slot, &Extension::network_available
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::online_entry,
        [](void* context, const char** reason) {
            return oa::app::first_extension_to_take(
                state_of(context).items,
                &Item::slot,
                &Extension::online_entry,
                [](OnlineEntry answer) {
                    return answer == OnlineEntry::taken || answer == OnlineEntry::refused;
                },
                OnlineEntry::unavailable,
                reason
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::online_pump,
        [](void* context, uint32_t clock_ms) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::online_pump, clock_ms
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items, &Item::slot, state.combined, &Extension::online_dialogue, [](void* context) {
            using Dialogue = ui::screens_multiplayer::WarRoomDialogue;
            return oa::app::first_extension_to_take(
                state_of(context).items,
                &Item::slot,
                &Extension::online_dialogue,
                [](Dialogue* answer) { return answer != nullptr; },
                static_cast<Dialogue*>(nullptr)
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items, &Item::slot, state.combined, &Extension::online_leave, [](void* context) {
            oa::app::call_every_extension_reversed(
                state_of(context).items, &Item::slot, &Extension::online_leave
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items, &Item::slot, state.combined, &Extension::shutdown, [](void* context) {
            oa::app::call_every_extension_reversed(
                state_of(context).items, &Item::slot, &Extension::shutdown
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::lobby_launch,
        [](void* context, const LobbyRequest& request) {
            return oa::app::first_extension_to_take(
                state_of(context).items,
                &Item::slot,
                &Extension::lobby_launch,
                [](LobbyLaunch answer) { return answer == LobbyLaunch::started; },
                LobbyLaunch::declined,
                request
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::battle_handover,
        [](void* context, const BattleHandover& battle) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::battle_handover, battle
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::end_of_game_report,
        [](void* context, const GameReport& report) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::end_of_game_report, report
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::take_war_room_launch,
        [](void* context, WarRoomLaunch* launch) {
            return oa::app::first_extension_to_take(
                state_of(context).items, &Item::slot, &Extension::take_war_room_launch, launch
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::war_room_battle_started,
        [](void* context, const WarRoomBattleStart& start) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::war_room_battle_started, start
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::war_room_battle_scores,
        [](void* context, const WarRoomLaunchEnd& scores) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::war_room_battle_scores, scores
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::war_room_launch_ended,
        [](void* context, WarRoomLaunchEnd* end) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::war_room_launch_ended, end
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::war_room_battle_left,
        [](void* context) {
            oa::app::call_every_extension(
                state_of(context).items, &Item::slot, &Extension::war_room_battle_left
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::war_room_session_named,
        [](void* context) {
            return oa::app::first_extension_to_take(
                state_of(context).items, &Item::slot, &Extension::war_room_session_named
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::war_room_launch_notice,
        [](void* context) {
            return oa::app::first_extension_to_take(
                state_of(context).items,
                &Item::slot,
                &Extension::war_room_launch_notice,
                [](const char* answer) { return answer != nullptr; },
                static_cast<const char*>(nullptr)
            );
        }
    );
    oa::app::combine_extension_hook(
        state.items,
        &Item::slot,
        state.combined,
        &Extension::take_war_room_disconnect,
        [](void* context, WarRoomDisconnect* drop) {
            return oa::app::first_extension_to_take(
                state_of(context).items, &Item::slot, &Extension::take_war_room_disconnect, drop
            );
        }
    );
}

} // namespace

// The list belongs to the game, not the process. Count its actual storage
// on the engine heap so shutdown can account for it even with no extensions.
struct ExtensionList::State : ListState {
    static void* operator new(std::size_t bytes) {
        if (void* block = oa::platform::heap_alloc(bytes, "Kingdoms extension table"))
            return block;
        throw std::bad_alloc();
    }

    static void operator delete(void* block) noexcept { oa::platform::heap_free(block); }
};

ExtensionList::ExtensionList(std::span<const RegisteredExtension> extensions, bool running)
    : state_(std::make_unique<State>()) {
    for (const RegisteredExtension& extension : extensions) {
        Item item;
        item.name = extension.name;
        item.slot.init = extension.init;
        item.slot.release = extension.release;
        state_->items.push_back(item);
    }
    if (!running)
        return;
    try {
        activate();
    } catch (...) {
        oa::app::release_extension_slots(state_->items, &Item::slot);
        throw;
    }
}

ExtensionList::~ExtensionList() {
    if (state_ == nullptr)
        return;
    oa::app::release_extension_slots(state_->items, &Item::slot);
}

void ExtensionList::activate() {
    if (state_->running)
        return;
    for (Item& item : state_->items)
        oa::app::activate_extension_slot(item.slot, item.name);
    state_->running = true;
    state_->combined = {};
    install(*state_);
}

void ExtensionList::deactivate() {
    if (!state_->running)
        return;
    state_->running = false;
    state_->combined = {};
    oa::app::release_extension_slots(state_->items, &Item::slot);
}

bool ExtensionList::running() const noexcept {
    return state_->running;
}

const Extension& ExtensionList::table() const noexcept {
    return state_->combined;
}

void* ExtensionList::context_of(const char* name) const noexcept {
    if (name == nullptr || !state_->running)
        return nullptr;
    for (const Item& item : state_->items) {
        if (item.name != nullptr && std::strcmp(item.name, name) == 0)
            return item.slot.active ? item.slot.table.context : nullptr;
    }
    return nullptr;
}

RunningExtensions::RunningExtensions() : list_(registered_extensions(), true) {
}

RunningExtensions::~RunningExtensions() = default;

const Extension& RunningExtensions::table() const noexcept {
    return list_.table();
}

bool extension_honours_option(const Extension& table, const char* option) {
    return call_hook_or_raise<&Extension::honours_option>(table, option);
}

void notify_run_paths(const Extension& table, const RunPaths& paths) {
    call_hook_or_raise<&Extension::run_paths>(table, paths);
}

bool war_room_network_available(const Extension& table) {
    return call_hook_or_raise<&Extension::network_available>(table);
}

WarRoomEntryResult offer_war_room(const Extension& table) {
    WarRoomEntryResult result;
    const char* reason = nullptr;
    const OnlineEntry answer = call_hook_or_raise<&Extension::online_entry>(table, &reason);
    if (answer == OnlineEntry::refused) {
        result.notice = reason != nullptr ? reason : war_room_could_not_open;
        return result;
    }
    if (answer == OnlineEntry::taken) {
        result.opened = true;
        return result;
    }
    result.notice = war_room_not_in_this_build;
    return result;
}

void pump_war_room(const Extension& table, uint32_t clock_ms) {
    call_hook_or_raise<&Extension::online_pump>(table, clock_ms);
}

namespace runtime_calls {
namespace {

const Extension* live_match_table = nullptr;

} // namespace

void arm_live_war_room_pump(const Extension& table) {
    live_match_table = &table;
}

void disarm_live_war_room_pump() {
    live_match_table = nullptr;
}

void pump_live_war_room_during_match() {
    if (live_match_table == nullptr)
        return;
    const auto live = oa::platform::environment_value("OA_BY_LIVE_SERVER");
    if (!live || live->empty())
        return;
    using clock = std::chrono::steady_clock;
    static clock::time_point last{};
    const auto now = clock::now();
    if (last.time_since_epoch().count() != 0 && now - last < std::chrono::milliseconds(100))
        return;
    last = now;
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch());
    pump_war_room(*live_match_table, static_cast<uint32_t>(milliseconds.count()));
}

} // namespace runtime_calls

ui::screens_multiplayer::WarRoomDialogue* war_room_dialogue(const Extension& table) {
    return call_hook_or_raise<&Extension::online_dialogue>(table);
}

void leave_war_room(const Extension& table) {
    call_hook_or_raise<&Extension::online_leave>(table);
}

void shutdown_extensions(const Extension& table) {
    call_hook_or_raise<&Extension::shutdown>(table);
}

LobbyLaunch offer_lobby_launch(const Extension& table, const LobbyRequest& request) {
    if (call_hook_or_raise<&Extension::lobby_launch>(table, request) == LobbyLaunch::started)
        return LobbyLaunch::started;
    return LobbyLaunch::declined;
}

void hand_over_battle(const Extension& table, const BattleHandover& battle) {
    call_hook_or_raise<&Extension::battle_handover>(table, battle);
}

void report_end_of_game(const Extension& table, const GameReport& report) {
    call_hook_or_raise<&Extension::end_of_game_report>(table, report);
}

bool take_war_room_launch(const Extension& table, WarRoomLaunch* launch) {
    return call_hook_or_raise<&Extension::take_war_room_launch>(table, launch);
}

void start_war_room_battle(const Extension& table, const WarRoomBattleStart& start) {
    call_hook_or_raise<&Extension::war_room_battle_started>(table, start);
}

void report_war_room_scores(const Extension& table, const WarRoomLaunchEnd& scores) {
    call_hook_or_raise<&Extension::war_room_battle_scores>(table, scores);
}

void end_war_room_launch(const Extension& table, WarRoomLaunchEnd* end) {
    call_hook_or_raise<&Extension::war_room_launch_ended>(table, end);
}

void leave_war_room_battle(const Extension& table) {
    call_hook_or_raise<&Extension::war_room_battle_left>(table);
}

bool war_room_session_named(const Extension& table) {
    return call_hook_or_raise<&Extension::war_room_session_named>(table);
}

const char* war_room_launch_notice(const Extension& table) {
    return call_hook_or_raise<&Extension::war_room_launch_notice>(table);
}

bool take_war_room_disconnect(const Extension& table, WarRoomDisconnect* drop) {
    return call_hook_or_raise<&Extension::take_war_room_disconnect>(table, drop);
}

} // namespace oa::kingdoms::app
