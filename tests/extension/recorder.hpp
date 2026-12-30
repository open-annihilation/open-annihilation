// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The recorder test extensions: the recorder (recorder.cpp), which fills
// every hook of oa-game's extension table, and the follower (follower.cpp),
// an extension built on it whose library links the recorder's, which fills
// every hook but those one extension at most may fill. Both count their
// calls in the process's one record (hook_record.hpp), which goes to the file
// --record-hooks names when oa-game exits.
#pragma once

#include "hook_record.hpp"

#include "oa/app/extension.hpp"

/// Fills the recorder's Total Annihilation table (its oa_add_extension INIT).
///
/// @param[out] table the recorder's table, zeroed on entry
void oa_extension_init_recorder(oa::app::Extension* table);

/// Fills the recorder's shell table (its oa_add_extension SHELL_INIT).
///
/// @param[out] table the recorder's shell table, zeroed on entry
void oa_extension_init_recorder_shell(oa::app::ShellExtension* table);

/// Fills the follower's Total Annihilation table (its oa_add_extension INIT).
///
/// With OA_RECORDER_FOLLOWER_FRONTEND_GAME set to 1 in the environment it
/// fills frontend_game too, which the recorder fills: the game must refuse
/// to start.
///
/// @param[out] table the follower's table, zeroed on entry
void oa_extension_init_recorder_follower(oa::app::Extension* table);

/// Fills the follower's shell table (its oa_add_extension SHELL_INIT).
///
/// @param[out] table the follower's shell table, zeroed on entry
void oa_extension_init_recorder_follower_shell(oa::app::ShellExtension* table);
