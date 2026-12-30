// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Writing a saved game over an older one, so that a full disk or a failed
// write never costs the player both.
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

namespace oa::data::save_bank {

/// Writes a save, and the note beside it, over the ones that are there.
///
/// Both files are first written whole under names of their own in the same
/// folder, "oa-save", a number and ".tmp", which no list of saves shows. Only
/// then does the save take its name, and after it the note. When the save
/// fails, the old save and the old note are as they were, a file that was not
/// there is still not there, and no other file is left. A symbolic link stays
/// a link: the file it leads to is replaced, in that file's folder.
///
/// A save that may not be written to is refused, and so is a missing folder.
/// Two saves are refused that writing straight over the old file would have
/// managed: one in a folder that takes no new files, and one on a disk
/// without room for the old and the new files together.
///
/// Windows does not replace a file that another program has open. Each file
/// is tried for two seconds; then the save is refused. A note that may not be
/// written to, or that another program still has open by then, stays as it
/// is: the new save then lies beside the old note.
///
/// A program that ends between the two renames leaves the new save whole
/// beside the old note. Windows 95 needs two moves to replace a file, and a
/// program that ends between them leaves the old file whole under another
/// name in the folder ("oa", a number and ".TMP") and none under its own.
/// What a program that ended in the middle left under an "oa-save" name is
/// removed by a later save, once it is an hour old.
///
/// @param save the save's path
/// @param bytes the save's contents
/// @param note the note's path; not used when `text` is empty
/// @param text the note's contents; empty leaves a note that is there alone
/// @return true when the save holds its new contents
[[nodiscard]] bool replace_save(
    const std::filesystem::path& save,
    std::span<const uint8_t> bytes,
    const std::filesystem::path& note = {},
    std::string_view text = {}
) noexcept;

} // namespace oa::data::save_bank
