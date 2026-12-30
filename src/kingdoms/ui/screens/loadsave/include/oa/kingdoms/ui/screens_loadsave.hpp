// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game chooser shared by the campaign, skirmish and pause menus.
#pragma once

#include "oa/kingdoms/ui/ingame_menus.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::screens_loadsave {

/// The file services of the current profile. Missing calls stop the program.
struct FileHooks {
    void* context{};
    /// Returns the matching file count, excluding directories.
    uint32_t (*count)(void*, const char* pattern){};
    /// Returns the matching leaf names in menu order, valid until the next scan.
    /// The directory can change between counting and listing.
    std::span<const std::string_view> (*list)(void*, const char* pattern){};
    /// Capitalises the initial of each space-separated word in the terminated name.
    void (*capitalise)(void*, char* name){};
};

/// Checks a name without its .tak extension against the campaign progress files.
///
/// @param stem proposed or existing saved-game name without the extension
/// @return true when the name is reserved for chapter progress
[[nodiscard]] bool is_campaign_progress_name(std::string_view stem);

/// Opens the chooser, or shows the empty-folder notice when loading.
///
/// @param mode one to load, any other value to save
/// @param[in,out] menus current mission, desktop and dialog services
/// @param files current profile's file services
/// @return the desktop-owned dialog, or null for a notice or allocation failure
[[nodiscard]] ingame_menus::SaveLoadGame*
save_open_saved_games_list(int32_t mode, ingame_menus::Menus& menus, const FileHooks& files);

/// Replaces the list and its packed filename strings, retaining the selected index.
/// Bind this to MenuHooks::fill_names. The caller refreshes the preview afterwards.
///
/// @param[in,out] dialog chooser being opened or refreshed
/// @param[in,out] rows the stored GameNameTemplate group
/// @param[in,out] menus desktop, list and message services
/// @param files current profile's file services
void fill_saved_game_list(
    ingame_menus::SaveLoadGame& dialog,
    std::istream& rows,
    ingame_menus::Menus& menus,
    const FileHooks& files
);

} // namespace oa::kingdoms::ui::screens_loadsave
