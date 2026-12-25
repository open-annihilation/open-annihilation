// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hook-error traits for Kingdoms' extension table (extension.hpp).
//
// The guarded calls (call_hook, call_hook_or_raise, call_hook_or_report),
// HookTraits and the extension-list combinators live in
// oa/app/shell/hook_call.hpp. The check of hook calls fails when engine code
// calls a hook pointer other than through call_hook.
#pragma once

#include "oa/app/shell/hook_call.hpp"
#include "oa/kingdoms/app/extension.hpp"

namespace oa::kingdoms::app {

using oa::app::call_hook;
using oa::app::call_hook_or_raise;
using oa::app::call_hook_or_report;
using oa::app::HookEntry;
using oa::app::HookError;
using oa::app::HookErrorHandling;
using oa::app::HookTraits;

OA_HOOK_ENTRY(Extension, honours_option, raise);
OA_HOOK_ENTRY(Extension, run_paths, raise);
OA_HOOK_ENTRY(Extension, network_available, raise);
OA_HOOK_ENTRY(Extension, online_entry, raise);
OA_HOOK_ENTRY(Extension, online_pump, raise);
OA_HOOK_ENTRY(Extension, online_dialogue, raise);
OA_HOOK_ENTRY(Extension, online_leave, raise);
OA_HOOK_ENTRY(Extension, shutdown, raise);
OA_HOOK_ENTRY(Extension, lobby_launch, raise);
OA_HOOK_ENTRY(Extension, battle_handover, raise);
OA_HOOK_ENTRY(Extension, end_of_game_report, raise);
OA_HOOK_ENTRY(Extension, take_war_room_launch, raise);
OA_HOOK_ENTRY(Extension, war_room_battle_started, raise);
OA_HOOK_ENTRY(Extension, war_room_battle_scores, raise);
OA_HOOK_ENTRY(Extension, war_room_launch_ended, raise);
OA_HOOK_ENTRY(Extension, war_room_battle_left, raise);
OA_HOOK_ENTRY(Extension, war_room_session_named, raise);
OA_HOOK_ENTRY(Extension, war_room_launch_notice, raise);
OA_HOOK_ENTRY(Extension, take_war_room_disconnect, raise);

} // namespace oa::kingdoms::app
