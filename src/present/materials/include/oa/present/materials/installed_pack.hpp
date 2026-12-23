// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The list of installed graphics packs, and the lookup made from it. The
// list opens each pack's manifest and nothing else, so it can be read for a
// screen that names the packs. A lookup is made only when the picture claims
// programmable materials or draws on a card.

#pragma once

#include "oa/formats/graphics_pack.hpp"
#include "oa/present/materials.hpp"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::materials {

/// Reads an installed pack folder into a lookup.
///
/// `folder` is the pack's own folder, the one that holds `oagfx.yaml`, not
/// the Graphics folder above it. Each asset is installed under its original
/// with the pack's id and priority. The shader file, when named, is read
/// and discarded: the text is stored by the pack and is not run.
///
/// A `file` or `shader` path that contains a colon, a backslash, or a `.`
/// or `..` segment is refused before it is joined onto `folder`.
///
/// When `programmable_materials` is false, the result is null, `error` is
/// cleared, and the folder is not opened.
///
/// @param folder the installed pack folder
/// @param programmable_materials the picture claims programmable materials
/// @param[out] error why the folder was not loaded; cleared on success and
///             when `programmable_materials` is false
/// @param installed_byte_cap how many picture bytes the lookup stores. A
///        surface whose pictures do not fit is refused.
/// @return the lookup, or null when the claim is off or the folder cannot be read
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_installed_folder(
    const std::filesystem::path& folder,
    bool programmable_materials,
    std::string& error,
    std::size_t installed_byte_cap = max_installed_bytes
);

/// Lists the installed graphics packs and optional standalone shaders.
///
/// @param graphics the player's Graphics folder; one that is not there has none
/// @param shaders the player's Shaders folder, or empty to omit standalone shaders
/// @return the folders holding the corresponding manifest, in path order
[[nodiscard]] std::vector<std::filesystem::path> installed_pack_folders(
    const std::filesystem::path& graphics, const std::filesystem::path& shaders = {}
);

/// Tells whether a folder holds a standalone shader package: a shader's
/// manifest and no graphics pack's.
///
/// @param folder the package's own folder
/// @return true when it does
[[nodiscard]] bool shader_package_folder(const std::filesystem::path& folder);

/// One graphics pack installed for the player, or carried by the mod played.
struct InstalledPack {
    std::filesystem::path folder{}; ///< the pack's own folder
    std::string id{};               ///< the pack's id; the folder's name when it was refused
    std::string name{};             ///< the pack's name; empty when it was refused
    std::string version{};          ///< the pack's version; empty when it was refused
    /// True when the pack supports the game being played. False for a refused
    /// pack, whose games are not known.
    bool for_this_game{false};
    std::vector<std::string> models{}; ///< the original of each model the pack replaces
    std::string refused{};             ///< why the manifest could not be read; empty when it was
    oa::formats::graphics_pack::Manifest manifest{}; ///< the manifest; empty when it was refused
};

/// Lists the graphics packs installed, and what each replaces.
///
/// The carried folders come first, in the order given, and the Graphics
/// folder's packs after them in path order, which is the order they are
/// installed in: at equal priority the later one wins a name. A pack for
/// another game and one whose manifest cannot be read are listed too. A
/// carried folder is listed even when it holds no manifest, as refused; one
/// that is a shader package is not a graphics pack and is left out. Only
/// manifests are opened. A playing id that is not a base game gives an empty
/// list and opens nothing.
///
/// @param graphics the player's Graphics folder; one that is not there has none
/// @param playing_id the base game being played
/// @param carried the pack folders the mod being played carries
/// @return the packs, in the order they are installed
[[nodiscard]] std::vector<InstalledPack> installed_packs(
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::span<const std::filesystem::path> carried = {}
);

/// Which parts of the installed graphics packs a lookup is read with.
enum class PackParts : uint8_t {
    /// Every part: pictures, models, materials, suns, effects and shaders.
    all,
    /// The models and the pictures their surfaces name, for a renderer that
    /// leaves the battlefield to the processor: no other file of a pack is
    /// opened, and no shader folder is read.
    models,
    /// The maps' suns, which the manifests hold: no other file is opened.
    suns,
};

/// Reads listed graphics packs, and standalone shader packages, into one lookup.
///
/// Installs the packs for the game being played, in the order given, and
/// passes over the others. The rules for priority, for a part that cannot be
/// read and for the notes are lookup_from_installed_folders'. A pack the
/// caller took off the list is not read. Each manifest is freed once its pack
/// is installed. A playing id that is not a base game gives an empty lookup,
/// and neither a pack nor a shader folder is read.
///
/// With PackParts::models only each pack's models are read, and of its
/// pictures those a model's surfaces name: no other picture, no material,
/// sun, effect or shader is read or held, and `shader_folders` is left alone.
/// With PackParts::suns the packs' suns are all that is held, and no file but
/// the manifests already listed is read.
///
/// @param listed the packs, from installed_packs
/// @param shader_folders the installed shader package folders
/// @param playing_id the base game being played
/// @param[out] notes where each pack or part passed over is noted; null keeps none
/// @param parts which parts of the packs are read
/// @param installed_byte_cap the most bytes of pictures and models the lookup
///     stores; a part there is no room for is noted and not read
/// @return the lookup, or null when the packs could not be held in memory
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_packs(
    std::vector<InstalledPack> listed,
    std::span<const std::filesystem::path> shader_folders,
    std::string_view playing_id,
    std::vector<std::string>* notes = nullptr,
    PackParts parts = PackParts::all,
    std::size_t installed_byte_cap = max_installed_bytes
);

/// Reads graphics packs and standalone shader packages into one lookup.
///
/// A folder with just a shader manifest contributes a shader for this game.
/// Those shaders precede the graphics packs' shaders in ascending id order.
/// A broken package adds one note naming its folder and the problem.
///
/// A folder whose supportedGames do not share a title with `playing_id` is
/// not installed. The others are installed in the order given. A higher
/// priority wins a shared name, and equal priority, the later folder wins.
/// A folder whose manifest cannot be read is passed over, and the others are
/// installed. Within a pack, an asset, surface, sun or shader that cannot be
/// read or stored is passed over alone, so the game draws its own picture or
/// model for that name and every other name keeps the pack's. Each pack or
/// part passed over adds one line to `notes`, of the form
/// "graphics pack PACK: PART: WHY", naming the pack by its id (by its folder
/// when the manifest cannot be read). When every folder is for another game,
/// the lookup is empty.
///
/// A playing id that is not a base game installs nothing. The lookup comes
/// back empty, `error` says the game is not known, and no folder is opened.
/// `totala`, `totala-demo`, `kingdoms` and `kingdoms-demo` are the base games.
///
/// When `programmable_materials` is false, the result is null, `error` is
/// cleared, and no folder is opened.
///
/// @param folders the installed graphics pack and shader package folders
/// @param programmable_materials the picture claims programmable materials
/// @param playing_id the base game being played
/// @param[out] error cleared when the folders were read and when
///             `programmable_materials` is false. Set when `playing_id` is
///             not a base game.
/// @param[out] notes where each pack or part passed over is noted; null
///             keeps no notes
/// @return the lookup, or null when the claim is off. Empty, and not null,
///         when `playing_id` is not a base game.
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_installed_folders(
    std::span<const std::filesystem::path> folders,
    bool programmable_materials,
    std::string_view playing_id,
    std::string& error,
    std::vector<std::string>* notes = nullptr
);

} // namespace oa::present::materials
