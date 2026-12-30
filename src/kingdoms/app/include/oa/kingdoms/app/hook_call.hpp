// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hook-error traits for Kingdoms' extension table (extension.hpp) and
// the War Room it hands over (war_room_hooks.hpp).
//
// The guarded calls (call_hook, call_hook_or_raise, call_hook_or_report) and
// HookTraits live in oa/app/shell/hook_call.hpp. The check of hook calls
// fails when engine code calls a hook pointer other than through call_hook,
// and when it calls a hook nowhere.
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
OA_HOOK_ENTRY(WarRoomHooks, network_available, raise);
OA_HOOK_ENTRY(WarRoomHooks, enter, raise);
OA_HOOK_ENTRY(WarRoomHooks, pump, raise);
OA_HOOK_ENTRY(WarRoomHooks, dialogue, raise);
OA_HOOK_ENTRY(WarRoomHooks, leave, raise);
OA_HOOK_ENTRY(WarRoomHooks, take_launch, raise);
OA_HOOK_ENTRY(WarRoomHooks, battle_started, raise);
OA_HOOK_ENTRY(WarRoomHooks, battle_scores, raise);
OA_HOOK_ENTRY(WarRoomHooks, launch_ended, raise);
OA_HOOK_ENTRY(WarRoomHooks, battle_left, raise);
OA_HOOK_ENTRY(WarRoomHooks, session_named, raise);
OA_HOOK_ENTRY(WarRoomHooks, launch_notice, raise);
OA_HOOK_ENTRY(WarRoomHooks, take_disconnect, raise);
OA_HOOK_ENTRY(WarRoomHooks, recorded_battle, raise);

} // namespace oa::kingdoms::app
