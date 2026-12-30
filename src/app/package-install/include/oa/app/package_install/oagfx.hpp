// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The oagfx kind: a graphics pack's manifest, what a folder of Graphics
// holds, where a pack installs.
#pragma once

#include "oa/app/package_install.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::app::package_install::oagfx {

/// The extension of a graphics-pack package, matched without case.
inline constexpr std::string_view oagfx_extension = ".oagfx";

/// The folder of the player's own folder that holds installed packs.
inline constexpr std::string_view graphics_folder_name = "Graphics";

/// The most bytes of one model file. A larger file is refused.
inline constexpr uint64_t most_model_bytes = uint64_t{256} << 20;

/// The most bytes of a file in a shader folder: its manifest or a source.
/// A larger file is refused.
inline constexpr uint64_t most_shader_bytes = uint64_t{256} << 10;

/// Reads an oagfx package's manifest, checks the files it may hold, that a
/// texture is the size its width, height and format describe, that a model
/// and the shader are within their limits, that requires.engine is met by
/// this build, and that supportedGames names the game being played. A list
/// left out means the base game. Nothing is written.
///
/// @param manifest the manifest's bytes
/// @param context the options, the source name and a reader for the files
/// @param[in,out] package receives what the pack installs
/// @param[out] problem why it was refused
/// @return true when the package can be installed
[[nodiscard]] bool read_manifest(
    std::span<const uint8_t> manifest,
    const ManifestContext& context,
    Package& package,
    Problem& problem
);

/// Reads what a folder in Graphics holds: its oagfx.yaml's id, name and version.
///
/// A folder named own-…, or one whose origin record says the player's own
/// changes, is not a package: an install leaves it as it is.
///
/// @param folder the folder
/// @return what it holds; other when it is not a folder of a graphics pack
[[nodiscard]] InstalledPackage read_installed(const std::filesystem::path& folder);

/// Reads what a graphics pack's .backup holds.
///
/// @param folder the pack's folder
/// @return nothing when it has no .backup; else what it holds, of kind
///         package only when it is a folder, not a link, whose oagfx.yaml
///         gives the folder's own id
[[nodiscard]] std::optional<InstalledPackage> read_backup(const std::filesystem::path& folder);

/// Plans an install from what Graphics/<id> holds and from both origin records.
///
/// A missing folder is installed with no question when the package came from
/// a catalogue, and asks first when the player opened the file. Nothing is
/// installed alongside. A catalogue package whose target's record names the
/// same registry replaces that folder with no question. The same id from
/// another registry asks. The same version asks to reinstall, another version
/// to update. A folder without this pack's oagfx.yaml, a folder the listing
/// marks as the player's own changes, and a folder named own-…, are left
/// alone and the install refused. The incoming revision is always 0.
///
/// @param incoming the pack the package installs, origin included
/// @param hooks what the folder holds
/// @return the plan
[[nodiscard]] InstallPlan plan_install(const Incoming& incoming, const FolderHooks& hooks);

} // namespace oa::app::package_install::oagfx
