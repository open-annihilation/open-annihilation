// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the key editor asks of the system, for every game: the dialog that
// names a file, and the shape of the keyboard. A game hands these to the
// editor through its KeyEditorHost. The dialog takes its own filters, so
// other questions for a file use it too.
#pragma once

#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/oa_layer/key_editor_screen.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <span>
#include <string>

namespace oa::ui::oa_layer {

/// Reports whether nobody would answer a file dialog of this run.
///
/// SDL's SDL_FILE_DIALOG_DRIVER names the program that asks for the file. A
/// run given one can be answered without a window of its own.
///
/// @param unattended the command line asked for no questions, or a check runs
/// @param window the game's window; null for a run without one
/// @return true for such a run, and for one without a window, or with a video
///     driver nobody watches, where no such program is named
[[nodiscard]] bool key_file_dialog_unanswered(bool unattended, const SDL_Window* window);

/// A question for one file, or for one folder.
struct FileQuestion {
    std::string title{};                             ///< the dialog's title
    std::span<const SDL_DialogFileFilter> filters{}; ///< the kinds of file it lists
    std::filesystem::path start{};                   ///< the folder it opens in, or empty
    bool save{false};                                ///< it names a file to write
    bool folder{false};                              ///< it asks for a folder, not a file
};

/// Asks the player for one file or folder with the system's dialog, and waits for the
/// answer.
///
/// @param window the window the dialog belongs to, or null
/// @param question what it asks
/// @return the file, a cancel, or why the dialog failed; a build without the
///     system's dialog (OA_NATIVE_FOLDER_DIALOG off) always fails
[[nodiscard]] KeyFilePick pick_file(SDL_Window* window, const FileQuestion& question);

/// Asks the player for the key editor's file with pick_file
/// (KeyEditorHost::pick_file).
///
/// @param window the window the dialog belongs to, or null
/// @param save true for SAVE FILE…, which names a key layout; false for
///     Import, which names a settings file
/// @param start the folder the dialog opens in
/// @param title the dialog's title
/// @return pick_file's answer
[[nodiscard]] KeyFilePick pick_key_file(
    SDL_Window* window, bool save, const std::filesystem::path& start, const std::string& title
);

/// Tells whether this build has the system's file dialog.
///
/// @return false where OA_NATIVE_FOLDER_DIALOG is off
[[nodiscard]] bool has_key_file_dialog() noexcept;

/// Returns the keyboard shape the system reports
/// (KeyEditorHost::keyboard_shape). On macOS that is Carbon's layout type.
/// Elsewhere it is a guess from the keys that print.
///
/// @param map the player's keyboard
/// @return ANSI, ISO or JIS
[[nodiscard]] oa::ui::kit::KeyboardShape
keyboard_shape(const oa::ui::key_bindings::KeyboardMap& map);

} // namespace oa::ui::oa_layer
