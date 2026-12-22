// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Graphics packs and individual shaders share folder protection, backup
// identity, install questions and the layout of a refusal.
#pragma once

#include "oa/app/package_install/prompts.hpp"

namespace oa::app::package_install::detail {

/// Reads a bounded manifest without treating a player's own folder as a package.
/// @param folder the folder to inspect
/// @param name the manifest file name
/// @param limit the most bytes to read
/// @param decode the kind's reader, returning an empty id on failure
/// @return the installed package, a missing folder or a folder to leave alone
[[nodiscard]] InstalledPackage read_visual_folder(
    const std::filesystem::path& folder,
    std::string_view name,
    std::size_t limit,
    InstalledPackage (*decode)(std::span<const uint8_t>)
);

/// Checks that a backup belongs to the same package as the current folder.
/// @param folder the current folder
/// @param read the kind's folder reader
/// @return the backup if present
[[nodiscard]] std::optional<InstalledPackage> read_visual_backup(
    const std::filesystem::path& folder, InstalledPackage (*read)(const std::filesystem::path&)
);

/// Shows the reason and the first few diagnostic lines.
/// @param title the kind's refusal title
/// @param file_name the file opened
/// @param problem what failed
/// @param reason the kind's explanation
/// @param change_failed true when a change was undone
/// @return the notice with its OK button
[[nodiscard]] PackagePrompt visual_refusal(
    std::string_view title,
    std::string_view file_name,
    const Problem& problem,
    std::string reason,
    bool change_failed
);

} // namespace oa::app::package_install::detail

namespace oa::app::package_install::oagfx {

/// Asks before installing, replacing or reinstalling a pack or individual shader.
/// @param plan the change to offer
/// @param incoming the package the player opened
/// @param file_name its file name
/// @param shader whether to use shader wording and omit graphics pack revisions
/// @return the question and its buttons
[[nodiscard]] PackagePrompt visual_question(
    const InstallPlan& plan, const Incoming& incoming, std::string_view file_name, bool shader
);

} // namespace oa::app::package_install::oagfx
