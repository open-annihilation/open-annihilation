// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The recorder's Kingdoms half: a test extension that fills every hook of
// Kingdoms' table, of the War Room it hands over and of the shell's session
// hooks, and records each call as "kingdoms.<hook>". Its War Room calls the
// build's own, when there is one, and answers for it; an answer other than
// the one of a null hook is recorded as "taken". One extension at most may
// hand over a War Room, so the build registers its own one through the init
// here that keeps the record for the recorder. It honours --record-hooks,
// which the recorder takes. Kingdoms runs as it does without it.

#include "hook_record.hpp"

#include "oa/kingdoms/app/extension.hpp"

#include <cstring>
#include <type_traits>

#ifdef OA_RECORD_WAR_ROOM
void oa_extension_init_kingdoms_warroom(oa::kingdoms::app::Extension* table);
#endif

namespace {

using namespace oa::kingdoms::app;
using oa::app::ShellExtension;
using oa::app::ShellSession;
using oa::app::hook_recorder::record;

static_assert(
    kingdoms_extension_api_version == 13, "Kingdoms' table changed: record every hook of it here"
);
static_assert(
    sizeof(Extension) == sizeof(void*) * 3 && sizeof(WarRoomHooks) == sizeof(void*) * 14,
    "Kingdoms' hooks changed: record every one of them here"
);

/// The War Room of this build, without hooks when it has none.
WarRoomHooks real;

/// A War Room hook that records its call and passes it on.
template <auto Hook>
struct Recorded;

template <
    typename Answer,
    typename... Parameters,
    Answer (*WarRoomHooks::*Hook)(void*, Parameters...)>
struct Recorded<Hook> {
    static inline const char* name{};

    static Answer call(void* /*context*/, Parameters... parameters) {
        if constexpr (std::is_void_v<Answer>) {
            record(name);
            if (real.*Hook != nullptr)
                (real.*Hook)(real.context, parameters...);
        } else {
            const Answer answer =
                real.*Hook != nullptr ? (real.*Hook)(real.context, parameters...) : Answer{};
            record(name, answer != Answer{} ? "taken" : nullptr);
            return answer;
        }
    }
};

template <auto Hook>
auto recorded(const char* name) {
    Recorded<Hook>::name = name;
    return Recorded<Hook>::call;
}

const char* stage_name(oa::app::FrameStage stage) {
    switch (stage) {
    case oa::app::FrameStage::pump:
        return "pump";
    case oa::app::FrameStage::after_pump:
        return "after_pump";
    case oa::app::FrameStage::presented:
        return "presented";
    }
    return "unknown";
}

} // namespace

#ifdef OA_RECORD_WAR_ROOM
/// Fills the table of the build's War Room, whose record the recorder hands
/// over in its stead (cmake/OaBoneyards.cmake registers this init).
///
/// @param[out] table the War Room's table, zeroed on entry
void oa_extension_init_recorded_kingdoms_warroom(Extension* table) {
    oa_extension_init_kingdoms_warroom(table);
    real = *table->war_room;
    table->war_room = nullptr;
}
#endif

void oa_extension_init_kingdoms_recorder(Extension* table) {
    static const WarRoomHooks war_room{
        .network_available =
            recorded<&WarRoomHooks::network_available>("kingdoms.network_available"),
        .enter = recorded<&WarRoomHooks::enter>("kingdoms.enter"),
        .pump = recorded<&WarRoomHooks::pump>("kingdoms.pump"),
        .dialogue = recorded<&WarRoomHooks::dialogue>("kingdoms.dialogue"),
        .leave = recorded<&WarRoomHooks::leave>("kingdoms.leave"),
        .take_launch = recorded<&WarRoomHooks::take_launch>("kingdoms.take_launch"),
        .battle_started = recorded<&WarRoomHooks::battle_started>("kingdoms.battle_started"),
        .battle_scores = recorded<&WarRoomHooks::battle_scores>("kingdoms.battle_scores"),
        .launch_ended = recorded<&WarRoomHooks::launch_ended>("kingdoms.launch_ended"),
        .battle_left = recorded<&WarRoomHooks::battle_left>("kingdoms.battle_left"),
        .session_named = recorded<&WarRoomHooks::session_named>("kingdoms.session_named"),
        .launch_notice = recorded<&WarRoomHooks::launch_notice>("kingdoms.launch_notice"),
        .take_disconnect = recorded<&WarRoomHooks::take_disconnect>("kingdoms.take_disconnect"),
    };
    table->honours_option = [](void*, const char* option) {
        record("kingdoms.honours_option");
        return std::strcmp(option, oa::app::hook_recorder::counts_option) == 0;
    };
    table->war_room = &war_room;
}

void oa_extension_init_kingdoms_recorder_shell(ShellExtension* table) {
    table->startup = [](void*, ShellSession* session) {
        static_cast<void>(session_paths(session));
        record("kingdoms.startup");
    };
    table->ready = [](void*, ShellSession*) { record("kingdoms.ready"); };
    table->frame = [](void*, ShellSession*, oa::app::FrameStage stage) {
        record("kingdoms.frame", stage_name(stage));
    };
    table->shutdown = [](void*, ShellSession*) { record("kingdoms.shutdown"); };
    table->release_runtime = [](void*, ShellSession*) { record("kingdoms.release_runtime"); };
}
