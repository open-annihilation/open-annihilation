// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Save List and Load List (SAVELIST.GUI and LOADLIST.GUI), which Unit
// Restrictions opens: the unit limits kept in *.LST files in the save directory.
#pragma once

#include "oa/ui/frontend/savegame_dialogs.hpp"
#include "oa/ui/frontend_multiplayer/restrict.hpp"

namespace oa::ui::frontend_multiplayer {

/// Sets GAMENAME from the selected GAMES entry; with none it keeps its text, as in 3.1c.
///
/// @param[in,out] panel The loaded list dialog.
/// @param context The listed files.
void restrict_sync_name(Panel& panel, const frontend::SaveDialogContext& context);

/// Sets up SAVELIST.GUI.
///
/// The save directory is created and its lists fill GAMES, the newest first,
/// with the first one picked and named in GAMENAME, which takes the keys, and
/// of them only letters, digits, spaces, '_' and '\''. DELETE is hidden while no list exists.
///
/// @param[in,out] panel The loaded SAVELIST.GUI.
/// @param[in,out] context Directory services; its list is replaced.
void restrict_enter_save(Panel& panel, frontend::SaveDialogContext& context);

/// Sets up LOADLIST.GUI.
///
/// GAMES is filled as in Save List and takes the keys, so Up and Down pick a
/// list; DELETE and GAMENAME are hidden.
///
/// @param[in,out] panel The loaded LOADLIST.GUI.
/// @param[in,out] context Directory services; its list is replaced.
/// @return false when no list exists; the panel then stays as it was.
bool restrict_enter_load(Panel& panel, frontend::SaveDialogContext& context);

/// Handles a click on SAVELIST.GUI.
///
/// CANCEL plays "Previous". DELETE plays "SMLBUTTON", removes the picked
/// list at once and lists the others again with the first one picked; after
/// the last list GAMENAME keeps its name. GAMES
/// (pressed twice), LOAD or GAMENAME (Return) plays "Options" and gives the
/// path of the list named in GAMENAME. The window closes unless the panel's
/// selection is cleared, as DELETE clears it.
///
/// @param lobby Lobby state whose services play the sounds.
/// @param[in,out] panel The loaded dialog.
/// @param[in,out] context Directory services and list.
/// @return cancelled, refreshed, or save with the path to write; none for an
///         empty name, which closes the window and saves nothing, and for a
///         name that is no file name, which leaves the window open.
frontend::SaveDialogResult
restrict_on_save_click(Lobby& lobby, Panel& panel, frontend::SaveDialogContext& context);

/// Handles a click on LOADLIST.GUI.
///
/// CANCEL plays "Previous". LOAD or GAMES (pressed twice) plays "Options"
/// and gives the picked list's path, empty without a valid selection. The
/// window closes unless the panel's selection is cleared.
///
/// @param lobby Lobby state whose services play the sounds.
/// @param[in,out] panel The loaded dialog.
/// @param context The listed files.
/// @return cancelled, or load with the path to read; none otherwise.
frontend::SaveDialogResult
restrict_on_load_click(Lobby& lobby, Panel& panel, const frontend::SaveDialogContext& context);

/// Writes the limits of Unit Restrictions' rows to a list file.
///
/// @param lobby Lobby state holding the unit table.
/// @param restrict Restriction panel state.
/// @param files Directory services.
/// @param path The path restrict_on_save_click gave.
/// @return false when the file could not be written.
bool restrict_write_list(
    const Lobby& lobby,
    const RestrictPanel& restrict,
    const frontend::SaveFiles& files,
    const char* path
);

/// Reads a list file into Unit Restrictions, as if each limit were set by hand.
///
/// A unit the list does not name keeps its limit, and a unit of the list the
/// game does not have is passed over. Every limit that changes is sent to the
/// other players.
///
/// @param[in,out] lobby Lobby state holding the unit table and sync records.
/// @param[in,out] restrict Restriction panel state.
/// @param[in,out] panel RESTRICT2.GUI's panel.
/// @param files Directory services.
/// @param path The path restrict_on_load_click gave.
/// @return false when the file could not be read; nothing changes then.
bool restrict_read_list(
    Lobby& lobby,
    RestrictPanel& restrict,
    Panel& panel,
    const frontend::SaveFiles& files,
    const char* path
);

} // namespace oa::ui::frontend_multiplayer
