// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The oagfx kind: a graphics pack's manifest, what a folder of Graphics
// holds, where a pack installs, and the words the player is shown.
#pragma once

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/prompts.hpp"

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

/// Returns the prompt shown while a graphics pack is checked, unpacked or put
/// in place (INSTALLING GRAPHICS PACK).
///
/// @param incoming the pack
/// @param done_bytes the bytes hashed or unpacked so far
/// @param total_bytes the package file's size, or the bytes it unpacks to
/// @param phase what the prompt says
/// @param file_name the package's name, which the checking phase names
/// @return the prompt: CANCEL
[[nodiscard]] PackagePrompt installing_prompt(
    const Incoming& incoming,
    uint64_t done_bytes,
    uint64_t total_bytes,
    InstallingPhase phase,
    std::string_view file_name
);

/// Returns the question a plan asks.
///
/// A new pack the player opened asks "Install the graphics pack {name}
/// {version}?". An update and a reinstall name the versions, and a replace
/// across registries names both. Nothing offers Install alongside. PLAY NOW
/// is not offered.
///
/// @param plan the plan, one of the ask kinds
/// @param incoming the pack
/// @param file_name the package's name
/// @param root the Graphics folder
/// @param played unused; a pack is never what the game plays
/// @return the prompt
[[nodiscard]] PackagePrompt question_prompt(
    const InstallPlan& plan,
    const Incoming& incoming,
    std::string_view file_name,
    const std::filesystem::path& root,
    bool played
);

/// Returns the prompt that says a graphics pack was installed (GRAPHICS PACK
/// INSTALLED).
///
/// PLAY NOW is not offered: installing a pack does not change the game.
///
/// @param incoming the pack
/// @param folder its folder
/// @param play_now unused; PLAY NOW is not offered
/// @return the prompt: OPEN FOLDER, OK
[[nodiscard]] PackagePrompt
installed_prompt(const Incoming& incoming, const std::filesystem::path& folder, bool play_now);

/// Returns the prompt that says a graphics pack's folder was updated or
/// installed again (GRAPHICS PACK UPDATED).
///
/// @param change what was done
/// @param now what the folder holds now
/// @param before what it held before
/// @param folder the folder
/// @param result what the change did
/// @param play_now unused; PLAY NOW is not offered
/// @return the prompt: OPEN FOLDER, OK
[[nodiscard]] PackagePrompt updated_prompt(
    Change change,
    const Incoming& now,
    const InstalledPackage& before,
    const std::filesystem::path& folder,
    const ChangeResult& result,
    bool play_now
);

/// Returns the sentence that says why a graphics pack was not installed.
///
/// @param problem the problem
/// @return the sentence
[[nodiscard]] std::string refusal_text(const Problem& problem);

/// Returns the prompt that says a graphics pack was not installed (GRAPHICS
/// PACK NOT INSTALLED): the reason, and at most three of its manifest's
/// diagnostics.
///
/// @param file_name the package's name
/// @param problem why
/// @param change_failed a change was tried and undone
/// @return the prompt: OK
[[nodiscard]] PackagePrompt
refused_prompt(std::string_view file_name, const Problem& problem, bool change_failed);

} // namespace oa::app::package_install::oagfx
