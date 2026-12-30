// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the Kingdoms table's hooks are combined, by the rules in extension.hpp,
// and the calls of the War Room with more to them than the hook's own answer.
#include "oa/kingdoms/app/extension_list.hpp"
#include "oa/kingdoms/app/hook_call.hpp"

#include "oa/platform/allocator.hpp"
#include "oa/platform/system.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <new>
#include <ranges>

namespace oa::kingdoms::app {

namespace {

// The list belongs to the game, not the process. Its storage is counted on
// the engine heap, so a shutdown can account for it even with no extensions.
struct KingdomsState final : oa::app::ExtensionListState<Extension> {
    static void* operator new(std::size_t bytes) {
        if (void* block = oa::platform::heap_alloc(bytes, "Kingdoms extension table"))
            return block;
        throw std::bad_alloc();
    }

    static void operator delete(void* block) noexcept { oa::platform::heap_free(block); }

    void combine() override {
        combined.context = this;
        oa::app::combine_hook(
            *this, &Extension::honours_option, [](void* context, const char* option) {
                return oa::app::first_extension_to_take(
                    *static_cast<KingdomsState*>(context), &Extension::honours_option, option
                );
            }
        );
        if (const auto owner = oa::app::only_owner(*this, &Extension::war_room, "war_room");
            owner != extensions.size())
            combined.war_room = extensions[owner].table.war_room;
    }
};

} // namespace

std::unique_ptr<oa::app::ExtensionListState<Extension>>
make_extension_list_state(const Extension*) {
    return std::make_unique<KingdomsState>();
}

WarRoomEntryResult offer_war_room(const WarRoomHooks& war_room) {
    WarRoomEntryResult result;
    const char* reason = nullptr;
    const OnlineEntry answer = call_hook_or_raise<&WarRoomHooks::enter>(war_room, &reason);
    if (answer == OnlineEntry::refused)
        result.notice = reason != nullptr ? reason : war_room_could_not_open;
    else if (answer == OnlineEntry::taken)
        result.opened = true;
    else
        result.notice = war_room_not_in_this_build;
    return result;
}

namespace runtime_calls {
namespace {

const WarRoomHooks* live_match = nullptr;

} // namespace

void arm_live_war_room_pump(const WarRoomHooks& war_room) {
    live_match = &war_room;
}

void disarm_live_war_room_pump() {
    live_match = nullptr;
}

void pump_live_war_room_during_match() {
    if (live_match == nullptr)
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
    call_hook_or_raise<&WarRoomHooks::pump>(
        *live_match, static_cast<uint32_t>(milliseconds.count())
    );
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
