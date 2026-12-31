// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mounts the archives a Kingdoms profile names, and the text that stops the
// start when one of them is missing or cannot be opened.
#pragma once

#include "oa/data/mod_profile.hpp"
#include "oa/formats/hpi.hpp"

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::data::mods {

/// What the Kingdoms start passes when it mounts a profile's archives.
struct KingdomsArchiveMount {
    /// True for the demo, which does not exclude a neighbouring demo archive.
    bool demo = false;
    /// The demo archive's file name. Left out of the full game's groups.
    std::string_view demo_archive{};
    /// The profile, or null when this run plays the installation alone.
    const oa::data::mod_profile::ModProfile* profile = nullptr;
    /// The profile file diagnostics name. Empty when there is no profile.
    std::filesystem::path profile_file{};
    /// The folder of the mod this run plays, whose archives need no signature. Empty for none.
    std::filesystem::path mod_folder{};
    /// The store the game folder was opened as.
    oa::AssetStore* store = nullptr;
    /// Counts archives this call mounts. May be null.
    std::size_t* archives_mounted = nullptr;
    /// Removable roots, after the game folder. Empty for a normal start.
    std::span<const std::filesystem::path> removable{};
    /// Called with the refusal text when a named archive cannot be used.
    void (*reject)(void* context, const std::string& problem) = nullptr;
    /// Passed to reject.
    void* reject_context = nullptr;
};

/// The refusal for named archives that failed, or empty when none did.
///
/// A mounted archive, one already mounted, a hiding file and a file a listed
/// folder left out are not refusals. A name that is not in the profile's
/// installation archives is not a refusal. Null profile refuses nothing.
///
/// @param profile the profile, or null
/// @param profile_file the file the diagnostic names
/// @param discovered what the store reported
/// @return the start's refusal, or empty
[[nodiscard]] std::string installation_archive_refusal(
    const oa::data::mod_profile::ModProfile* profile,
    const std::filesystem::path& profile_file,
    std::span<const oa::DiscoveredArchive> discovered
);

/// Puts the profile's archive names on the plan, mounts, and refuses a named
/// archive that is missing or cannot be opened.
///
/// The full game leaves the demo archive out of every group. It is not an
/// installation archive: a folder without that file still plays. A name the
/// profile lists is mounted before the hpi group and is not mounted again
/// with that group.
///
/// @param plan the Kingdoms discovery plan; archive names are written here
/// @param mount the store, the profile and where a refusal is delivered
/// @return false when a named archive cannot be used
[[nodiscard]] bool
take_kingdoms_archives(oa::DiscoveryPlan& plan, const KingdomsArchiveMount& mount);

} // namespace oa::kingdoms::data::mods
