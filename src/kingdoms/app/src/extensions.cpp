// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' extension list. While Kingdoms is not running the combined
// table's hooks are null, so no extension is called. While it is running the
// hooks follow the rules in extension.hpp.

#include "oa/kingdoms/app/extension.hpp"

#include "oa/kingdoms/app/hook_call.hpp"

#include "oa/platform/allocator.hpp"

#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

struct Item {
    const char* name{};
    void (*init)(Extension*){};
    void (*release)(void*){};
    Extension table{};
    bool filled{false};
};

struct ListState {
    std::vector<Item> items{};
    Extension combined{};
    bool running{false};
};

void fill_one(Item& item) {
    if (item.init == nullptr) {
        const char* const label = item.name != nullptr ? item.name : "(unnamed)";
        throw std::runtime_error(std::string("the extension ") + label + " registers no init");
    }
    item.table = {};
    item.init(&item.table);
    item.filled = true;
}

void release_owned(ListState& state) {
    for (auto item = state.items.rbegin(); item != state.items.rend(); ++item) {
        if (!item->filled || item->release == nullptr)
            continue;
        if (item->table.context != nullptr)
            item->release(item->table.context);
        item->filled = false;
    }
}

OnlineEntry combined_online_entry(void* context) {
    auto& state = *static_cast<ListState*>(context);
    for (auto item = state.items.rbegin(); item != state.items.rend(); ++item) {
        if (item->table.online_entry == nullptr)
            continue;
        if (call_hook_or_raise<&Extension::online_entry>(item->table) == OnlineEntry::taken)
            return OnlineEntry::taken;
    }
    return OnlineEntry::unavailable;
}

LobbyLaunch combined_lobby_launch(void* context, const LobbyRequest& request) {
    auto& state = *static_cast<ListState*>(context);
    for (auto item = state.items.rbegin(); item != state.items.rend(); ++item) {
        if (item->table.lobby_launch == nullptr)
            continue;
        const LobbyLaunch answer =
            call_hook_or_raise<&Extension::lobby_launch>(item->table, request);
        if (answer == LobbyLaunch::started)
            return LobbyLaunch::started;
    }
    return LobbyLaunch::declined;
}

void combined_battle_handover(void* context, const BattleHandover& battle) {
    auto& state = *static_cast<ListState*>(context);
    for (auto& item : state.items) {
        if (item.table.battle_handover == nullptr)
            continue;
        call_hook_or_raise<&Extension::battle_handover>(item.table, battle);
    }
}

void combined_end_of_game_report(void* context, const GameReport& report) {
    auto& state = *static_cast<ListState*>(context);
    for (auto& item : state.items) {
        if (item.table.end_of_game_report == nullptr)
            continue;
        call_hook_or_raise<&Extension::end_of_game_report>(item.table, report);
    }
}

void install(ListState& state) {
    state.combined.context = &state;
    state.combined.online_entry = combined_online_entry;
    state.combined.lobby_launch = combined_lobby_launch;
    state.combined.battle_handover = combined_battle_handover;
    state.combined.end_of_game_report = combined_end_of_game_report;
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
        item.init = extension.init;
        item.release = extension.release;
        state_->items.push_back(item);
    }
    if (!running)
        return;
    try {
        activate();
    } catch (...) {
        release_owned(*state_);
        throw;
    }
}

ExtensionList::~ExtensionList() {
    if (state_ == nullptr)
        return;
    release_owned(*state_);
}

void ExtensionList::activate() {
    if (state_->running)
        return;
    for (Item& item : state_->items) {
        if (!item.filled)
            fill_one(item);
    }
    state_->running = true;
    install(*state_);
}

void ExtensionList::deactivate() {
    if (!state_->running)
        return;
    state_->running = false;
    state_->combined = {};
    release_owned(*state_);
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
            return item.table.context;
    }
    return nullptr;
}

RunningExtensions::RunningExtensions() : list_(registered_extensions(), true) {
}

RunningExtensions::~RunningExtensions() = default;

const Extension& RunningExtensions::table() const noexcept {
    return list_.table();
}

WarRoomEntryResult offer_war_room(const Extension& table) {
    WarRoomEntryResult result;
    if (call_hook_or_raise<&Extension::online_entry>(table) == OnlineEntry::taken) {
        result.opened = true;
        return result;
    }
    result.notice = war_room_not_in_this_build;
    return result;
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

} // namespace oa::kingdoms::app
