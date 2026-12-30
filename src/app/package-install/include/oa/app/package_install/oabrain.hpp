// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The oabrain kind: a brain's manifest, what a folder of Brains holds,
// where a brain installs.
#pragma once

#include "oa/app/package_install.hpp"
#include "oa/data/brain_library/library.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::app::package_install::oabrain {

/// The extension of a brain package, matched without case.
inline constexpr std::string_view oabrain_extension = ".oabrain";

/// The folder of the player's own folder that holds installed brains.
/// The brain library defines the name; a seat uses the same one.
using oa::data::brain_library::brains_folder_name;

/// The most bytes of a brain's icon. A larger file is refused.
inline constexpr uint64_t most_icon_bytes = uint64_t{256} << 10;

/// The most pixels on one side of a brain's icon.
inline constexpr uint32_t most_icon_side = 256;

/// Reads an oabrain package's manifest and checks the files a brain may
/// hold, that every Lua file is source within the script limit, that its
/// icon is a square PNG within the limits, that each named network is
/// present and the networks together stay within their limit, that each
/// data table stays within its limit, and that requires.engine is met by
/// this build. Fills package.incoming. No script is parsed or run.
///
/// @param manifest the manifest's bytes
/// @param context the options, the source name and a reader for the scripts
///        and the icon
/// @param[in,out] package receives what the brain installs
/// @param[out] problem why it was refused
/// @return true when the package can be installed
[[nodiscard]] bool read_manifest(
    std::span<const uint8_t> manifest,
    const ManifestContext& context,
    Package& package,
    Problem& problem
);

/// Reads what a folder in Brains holds: its oabrain.yaml's id, name and
/// version.
///
/// @param folder the folder
/// @return what it holds; other when it is not a folder of a brain
[[nodiscard]] InstalledPackage read_installed(const std::filesystem::path& folder);

/// Reads what a brain's .backup holds.
///
/// @param folder the brain's folder
/// @return nothing when it has no .backup; else what it holds, of kind
///         package only when it is a folder, not a link, whose oabrain.yaml
///         gives the folder's own id
[[nodiscard]] std::optional<InstalledPackage> read_backup(const std::filesystem::path& folder);

/// Plans an install from what Brains/<id> holds and from both origin records.
///
/// A missing folder is installed with no question when the package came from
/// a catalogue, and asks first when the player opened the file. Nothing is
/// installed alongside. A catalogue package whose target's record names the
/// same registry replaces that folder with no question. The same id from
/// another registry asks. The same version asks to reinstall, another version
/// to update. A folder without this brain's oabrain.yaml is left alone and
/// the install refused. The incoming revision is always 0.
///
/// @param incoming the brain the package installs, origin included
/// @param hooks what the folder holds
/// @return the plan
[[nodiscard]] InstallPlan plan_install(const Incoming& incoming, const FolderHooks& hooks);

/// Checks the unpacked networks before they are put in place.
///
/// Reads the staged oabrain.yaml, then hashes each network file in 64 KiB
/// pieces and compares it with the SHA-256 the manifest names. A manifest
/// that does not read, or a network that is missing or does not match, refuses.
///
/// @param staging the unpacked folder
/// @param package the package
/// @param options unused; a brain's check reads the staged files
/// @param[out] problem why it was refused
/// @return true when every named network matches
[[nodiscard]] bool check_staged(
    const std::filesystem::path& staging,
    const Package& package,
    const PackageOptions& options,
    Problem& problem
);

} // namespace oa::app::package_install::oabrain
