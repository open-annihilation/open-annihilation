// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hook-error traits for the Total Annihilation extension table
// (extension.hpp) and an opened replay (ReplayHooks). The shell table's are
// beside the guarded calls (call_hook, call_hook_or_raise,
// call_hook_or_report), in oa/app/shell/hook_call.hpp.
//
// Each hook's handling is listed here and nowhere else; a hook with no entry
// does not compile, and the check-hook-calls test (tools/check_hook_calls.py)
// fails when engine code calls a hook pointer other than through call_hook,
// and when it calls a hook nowhere.
#pragma once

#include "oa/app/extension.hpp"
#include "oa/app/shell/hook_call.hpp"

namespace oa::app {

OA_HOOK_ENTRY(Extension, register_screens, raise);
OA_HOOK_ENTRY(Extension, register_settings_pages, raise);
OA_HOOK_ENTRY(Extension, frontend_entry, raise);
OA_HOOK_ENTRY(Extension, frontend_states, raise);
OA_HOOK_ENTRY(Extension, run_mode, raise);
OA_HOOK_ENTRY(Extension, start_scene, raise);
OA_HOOK_ENTRY(Extension, select_multiplayer, raise);
OA_HOOK_ENTRY(Extension, frontend_game, raise);
OA_HOOK_ENTRY(Extension, keep_stored_password, raise);
OA_HOOK_ENTRY(Extension, check_multiplayer_menu, raise);
OA_HOOK_ENTRY(Extension, state, raise);
OA_HOOK_ENTRY(Extension, simulation_step, report);
OA_HOOK_ENTRY(Extension, outcome_ready, raise);
OA_HOOK_ENTRY(Extension, match_game, raise);
OA_HOOK_ENTRY(Extension, match_event, report);
OA_HOOK_ENTRY(Extension, disconnect_text, raise);
OA_HOOK_ENTRY(Extension, give_resources, raise);
OA_HOOK_ENTRY(Extension, message_hooks, report);
OA_HOOK_ENTRY(Extension, player_gone, report);
OA_HOOK_ENTRY(Extension, console_host, raise);
OA_HOOK_ENTRY(Extension, check_console, raise);
OA_HOOK_ENTRY(Extension, draw_loading, report);
OA_HOOK_ENTRY(Extension, draw_match_hud, report);
OA_HOOK_ENTRY(Extension, draw_match_overlay, report);
OA_HOOK_ENTRY(Extension, pause_changed, report);
OA_HOOK_ENTRY(Extension, load_progress, report);
OA_HOOK_ENTRY(Extension, team_panel_host, raise);
OA_HOOK_ENTRY(Extension, close_requested, raise);
OA_HOOK_ENTRY(Extension, return_label, raise);
OA_HOOK_ENTRY(Extension, speed_changed, must_not_throw);
OA_HOOK_ENTRY(Extension, app_mode_set, must_not_throw);
OA_HOOK_ENTRY(Extension, open_recording, raise);
OA_HOOK_ENTRY(Extension, replay_frame, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_hold, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_play, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_pause, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_set_speed, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_step_speed, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_seek, must_not_throw);
OA_HOOK_ENTRY(Extension, replay_state, must_not_throw);
OA_HOOK_ENTRY(ReplayHooks, step, must_not_throw);
OA_HOOK_ENTRY(ReplayHooks, status, must_not_throw);
OA_HOOK_ENTRY(ReplayHooks, close, must_not_throw);

} // namespace oa::app
