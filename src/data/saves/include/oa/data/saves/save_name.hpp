// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The file a player's name for a saved game is kept in, in both games.
#pragma once

#include <span>
#include <string>
#include <string_view>

namespace oa::data::saves {

/// Names the file a saved game is written to.
///
/// A name that a save in the folder has means that save, whatever the name
/// is: first the file of exactly that name, then one that differs only in the
/// case of its ASCII letters. Any other name is taken when every system the
/// game runs on can keep a file of it. So it is refused when it is empty or
/// only spaces, starts with a dot, holds a control character or one of
/// \ / : * ? " < > |, or when the part before its first dot is a name Windows
/// keeps for a device. Letters of every language, dots inside the name and
/// spaces are taken as they are.
///
/// @param name the name the player gives, UTF-8
/// @param ending the ending of the game's saves, with its dot
/// @param files the names of the save files in the folder
/// @return the file's name; empty when the name is refused
[[nodiscard]] std::string save_file_name(
    std::string_view name, std::string_view ending, std::span<const std::string_view> files
);

} // namespace oa::data::saves
