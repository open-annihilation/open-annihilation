// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/package_install/prompts.hpp"

namespace oa::app::package_install::oashader {

extern const KindPrompts prompts;

/// Checks a shader package and its source before asking about installation.
/// @param bytes the manifest bytes
/// @param context the game and archive reader
/// @param[in,out] package the archive entries and resulting install identity
/// @param[out] problem why the package was refused
/// @return true for a shader accepted by the source checks
[[nodiscard]] bool read_manifest(
    std::span<const uint8_t> bytes,
    const ManifestContext& context,
    Package& package,
    Problem& problem
);

/// Reads the identity of an installed shader even if its source has changed.
/// @param folder the shader folder
/// @return the installed identity or the state of the folder
[[nodiscard]] InstalledPackage read_installed(const std::filesystem::path& folder);

/// Reads the version kept when a shader was updated.
/// @param folder the shader folder
/// @return its backup if present
[[nodiscard]] std::optional<InstalledPackage> read_backup(const std::filesystem::path& folder);

/// Checks the unpacked shader and its required expansions before placement.
/// @param staging the unpacked folder under Shaders
/// @param package the package the player accepted
/// @param options the game folder and profile for the install
/// @param[out] problem why the shader cannot be installed
/// @return true when the shader can be put in place
[[nodiscard]] bool check_staged(
    const std::filesystem::path& staging,
    const Package& package,
    const PackageOptions& options,
    Problem& problem
);

} // namespace oa::app::package_install::oashader
