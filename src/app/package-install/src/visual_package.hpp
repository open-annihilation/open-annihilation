// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Graphics packs and individual shaders share folder protection and backup
// identity.
#pragma once

#include "oa/app/package_install.hpp"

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

} // namespace oa::app::package_install::detail
