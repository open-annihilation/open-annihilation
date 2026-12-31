// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' own key table as the key editor changes it: Keys.tdf read into the
// editor's table, and the keys a save changed written back into the player's
// copy of it.
#pragma once

#include "oa/ui/key_bindings/legacy_import.hpp"
#include "oa/ui/key_editor/model.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

/// Reads the table for the editor: the keys a battle has, those of the game
/// without the player's file, and the commands no action of the registry does,
/// named in the player's language. The title is left to the caller.
///
/// @param store the game's files, the folder of the player's file among them
/// @param player the player's Keys.tdf, whether it is there or not
/// @param language the game's word for its language
/// @return the table
[[nodiscard]] oa::ui::key_editor::GameTable
read_key_table(const AssetStore& store, const std::filesystem::path& player, const char* language);

/// Reads a Keys.tdf as keys the editor can take into a layout. A command that no
/// action does is among them without an action, and so is not taken over.
///
/// @param text the file
/// @return the keys, in the order of the game's keys; nothing when the text is no
///         such file
[[nodiscard]] std::optional<oa::ui::key_bindings::LegacyRead>
import_key_table(std::string_view text);

/// Tells why the player's Keys.tdf cannot be read.
///
/// @param player the file, whether it is there or not
/// @return the sentence in the player's language; nothing when there is no
///         file or it reads
[[nodiscard]] std::optional<std::string> key_table_problem(const std::filesystem::path& player);

/// Writes changed keys into the player's Keys.tdf. A letter's change goes to its capital
/// too, as long as the two did the same: one key has both rows. Only their values change:
/// every other byte stays as the player or the installation wrote it. Without a
/// file of the player's, one is made from the installation's.
///
/// @param store the game's files
/// @param player the file to write
/// @param changed the keys, each with its new command, or an empty one for none
/// @return why nothing was written, in the player's language, or nothing when
///         the file was
[[nodiscard]] std::optional<std::string> write_key_table(
    const AssetStore& store,
    const std::filesystem::path& player,
    std::span<const oa::ui::key_editor::TableKey> changed
);

} // namespace oa::kingdoms::app
