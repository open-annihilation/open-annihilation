// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Settings' Game Content for whichever game is running: the bundles it lists,
// their check on a thread of its own, the copy its button starts, and the
// stray archives it offers to remove. Total Annihilation's settings call it
// themselves; Kingdoms reaches it by its services (game_switch::GameServices).
#pragma once

#include "oa/app/startup/game_locate.hpp"

#include "oa/app/game_files/content_copy.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/oa_layer.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

struct SDL_Window;

namespace oa::app {

/// The managed copy of the game files Game Content lists, checks and copies
/// into.
struct ManagedContent {
    std::span<const oa::data::content_bundles::Bundle> bundles{}; ///< the bundles listed
    std::filesystem::path folder{}; ///< the player's folder, which holds the copy; empty for none
    GameId game{GameId::totala};    ///< the game Copy again copies
    const StartOptions* options{};  ///< the parsed command line, which outlives the dialog
    /// Names the folders the games are installed in; it outlives the dialog.
    const oa::ui::game_switch::GameServices* games{};
};

/// Returns the bundles Total Annihilation's settings list, in the player's
/// folder: every one the engine knows but the War Room's package, which the
/// War Room fetches and checks itself and no copy of a game holds.
///
/// @param user_folder the player's folder
/// @param options the parsed command line, which outlives the dialog
/// @param games names the folders the games are installed in; it outlives the dialog
/// @return the content Settings lists
[[nodiscard]] ManagedContent managed_content(
    const std::filesystem::path& user_folder,
    const StartOptions& options,
    const oa::ui::game_switch::GameServices& games
);

/// Returns one game's own bundles in the player's folder: the game, what
/// extends it and its demo, without the War Room's package.
///
/// @param game the game
/// @param user_folder the player's folder
/// @param options the parsed command line, which outlives the dialog
/// @param games names the folders the games are installed in; it outlives the dialog
/// @return the content that game's Settings list
[[nodiscard]] ManagedContent managed_content_of(
    GameId game,
    const std::filesystem::path& user_folder,
    const StartOptions& options,
    const oa::ui::game_switch::GameServices& games
);

/// Lists the bundles in a dialog about to open, and starts their check.
///
/// @param[in,out] dialog the dialog
/// @param content what it lists
void fill_game_content(oa::ui::engine_settings::Dialog& dialog, const ManagedContent& content);

/// Writes the copy's progress or check result onto the rows of Game Content.
///
/// @param[in,out] dialog the open dialog
/// @param view the current state of the copy
/// @param before the rows before the copy began
void paint_game_content_copy(
    oa::ui::engine_settings::Dialog& dialog,
    const oa::ui::first_run::CopyView& view,
    const std::vector<oa::ui::engine_settings::GameContentRow>& before
);

/// Brings the rows up to date with the check and the copy.
///
/// @param[in,out] dialog the open dialog
/// @param[out] checked the check, once, as it finishes; otherwise left alone
/// @return true when the rows show something else
[[nodiscard]] bool refresh_game_content_rows(
    oa::ui::engine_settings::Dialog& dialog, std::optional<ContentCheck>& checked
);

/// Does what one of the page's buttons asks: Check again, Copy again from…
/// and a copy's Cancel. Any other action does nothing.
///
/// @param[in,out] dialog the open dialog
/// @param action the button's action
/// @param window the game's window, which a picker is attached to; null for none
/// @param content what the dialog lists
void take_game_content_request(
    oa::ui::engine_settings::Dialog& dialog,
    oa::ui::engine_settings::DialogAction action,
    SDL_Window* window,
    const ManagedContent& content
);

/// Takes the stray archive whose Remove… was pressed.
///
/// @param[in,out] dialog the open dialog, which forgets the press
/// @return the archive; none when none was pressed
[[nodiscard]] std::optional<oa::ui::engine_settings::GameContentStray>
take_pressed_stray(oa::ui::engine_settings::Dialog& dialog);

/// The question Remove… asks once before a stray archive goes.
///
/// @param stray the archive
/// @return Cancel followed by Move to Trash, or Delete where there is no trash
[[nodiscard]] oa::ui::kit::Question
stray_removal_question(const oa::ui::engine_settings::GameContentStray& stray);

/// Moves a stray archive to the trash and checks the copy again.
///
/// @param[in,out] dialog the open dialog, which shows why it could not be
///     moved; null once it has closed
/// @param stray the archive
/// @param content what the dialog lists
void remove_game_content_stray(
    oa::ui::engine_settings::Dialog* dialog,
    const oa::ui::engine_settings::GameContentStray& stray,
    const ManagedContent& content
);

/// Stops a check and a copy and waits for both, as the dialog closes.
void finish_game_content();

/// The layer's name for the main menu's notice about the game's files.
inline constexpr std::string_view content_notice_word = "content-notice";

/// Shows the main menu's notice about a copy whose files differ, with the list its Details…
/// opens over it. Any game shows it on its own layer.
///
/// @param layer the game's layer
/// @param main_menu the game's main menu
/// @param check what the start's check found
/// @param ok what OK and Escape do besides closing the notice
/// @param left tells, once a frame, that the main menu has gone and the notice must close
void show_content_notice_over(
    oa::ui::oa_layer::OaLayer& layer,
    oa::ui::oa_layer::GameScreen main_menu,
    const ContentCheck& check,
    std::function<void()> ok,
    std::function<bool()> left
);

} // namespace oa::app
