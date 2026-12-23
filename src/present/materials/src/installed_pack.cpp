// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lists the installed graphics packs and reads them into a lookup, their
// shaders included: each is read from its folder and checked, and one that
// cannot be is passed over alone. Full 3D compiles them when it draws.

#include "oa/present/materials/installed_pack.hpp"

#include "oa/formats/content_needs.hpp"
#include "oa/formats/graphics_pack.hpp"
#include "oa/present/shader_packs.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::present::materials {
namespace {

namespace fs = std::filesystem;
namespace packs = oa::formats::graphics_pack;

/// The most bytes of one picture or model this loader will read.
constexpr std::size_t most_asset_bytes = 256u * 1024u * 1024u;

/// Reads a file, stopping once it passes `most` bytes.
///
/// @param path the file
/// @param most the most bytes accepted
/// @param[out] bytes the bytes, when the file was within the limit
/// @param[out] error why it was not read
/// @return true when `bytes` holds the file
bool read_capped(
    const fs::path& path, std::size_t most, std::vector<uint8_t>& bytes, std::string& error
) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "the pack is missing a file it names";
        return false;
    }
    bytes.clear();
    for (std::istreambuf_iterator<char> at{in}, end; at != end; ++at) {
        if (bytes.size() >= most) {
            error = "a file in the pack is larger than it may be";
            return false;
        }
        bytes.push_back(static_cast<uint8_t>(*at));
    }
    return true;
}

/// Joins a package path onto a folder, refusing a colon before the join.
///
/// @param folder the pack folder
/// @param relative the package path
/// @param[out] joined the file, when the path was safe
/// @param[out] error why the path was refused
/// @return true when `joined` was set
bool join_pack_file(
    const fs::path& folder, std::string_view relative, fs::path& joined, std::string& error
) {
    if (relative.find(':') != std::string_view::npos) {
        error = "the pack names a path with a colon, and it is not joined to the folder";
        return false;
    }
    if (relative.empty() || relative.find('\\') != std::string_view::npos ||
        relative.front() == '/') {
        error = "the pack names a path this folder will not join";
        return false;
    }
    joined = folder;
    std::size_t start = 0;
    while (start < relative.size()) {
        const std::size_t slash = relative.find('/', start);
        const std::string_view part = relative.substr(
            start, slash == std::string_view::npos ? std::string_view::npos : slash - start
        );
        if (part.empty() || part == "." || part == "..") {
            error = "the pack names a path this folder will not join";
            return false;
        }
        joined /= std::string{part};
        if (slash == std::string_view::npos)
            break;
        start = slash + 1;
    }
    return true;
}

/// Words a log line names a pack's refused part by.
///
/// @param pack the pack's id, or its folder's name before the id is known
/// @param part what was refused: an asset's original, a map, or the manifest
/// @param why the refusal
/// @return "graphics pack PACK: PART: WHY"
std::string pack_note(std::string_view pack, std::string_view part, std::string_view why) {
    std::string note = "graphics pack ";
    note += pack;
    note += ": ";
    note += part;
    note += ": ";
    note += why;
    return note;
}

/// Installs one asset from the folder.
///
/// @param folder the pack folder
/// @param asset the manifest's asset
/// @param source the pack id and priority
/// @param lookup the lookup
/// @param[out] error why it was not installed
/// @return true when the asset was installed
bool install_asset(
    const fs::path& folder,
    const packs::Asset& asset,
    AssetSource source,
    Lookup& lookup,
    std::string& error
) {
    fs::path path;
    if (!join_pack_file(folder, asset.file, path, error))
        return false;
    // A file there is no room for is not read, so it takes no memory on the
    // way to being refused.
    std::error_code unknown_size;
    const uintmax_t size = fs::file_size(path, unknown_size);
    if (!unknown_size && size <= most_asset_bytes && size > lookup.room()) {
        error = "the packs' memory on this machine is full";
        return false;
    }
    std::vector<uint8_t> bytes;
    if (!read_capped(path, most_asset_bytes, bytes, error))
        return false;
    if (asset.role == packs::AssetRole::model) {
        if (bytes.empty()) {
            error = "the pack's model is empty";
            return false;
        }
        ModelAsset model;
        model.name = asset.original;
        model.bytes = bytes;
        model.surfaces = asset.surfaces;
        model.kept_pieces = asset.kept_pieces;
        const InstallResult result = lookup.install(model, source);
        if (result.status == InstallStatus::refused) {
            error = "the pack's model was not installed";
            return false;
        }
        return true;
    }
    const std::size_t channels = packs::bytes_per_pixel_of(asset.format);
    const uint64_t count =
        static_cast<uint64_t>(asset.width) * static_cast<uint64_t>(asset.height) * channels;
    if (asset.width <= 0 || asset.height <= 0 || count != bytes.size()) {
        error = "the pack's picture is not the size it names";
        return false;
    }
    TextureAsset texture;
    texture.name = asset.original;
    texture.picture.width = static_cast<uint32_t>(asset.width);
    texture.picture.height = static_cast<uint32_t>(asset.height);
    texture.picture.pixels = bytes;
    texture.picture.format = asset.format;
    texture.frame = asset.frame;
    texture.team = asset.team;
    const InstallResult result = lookup.install(texture, source);
    if (result.status == InstallStatus::refused) {
        error = "the pack's picture was not installed";
        return false;
    }
    return true;
}

/// A factor from 0 to 1, as a byte. 0 stays 0. 1 and above is 255.
///
/// @param value the factor
/// @return the byte
uint8_t scale_factor(double value) {
    const int scaled = static_cast<int>(value * 255.0 + 0.5);
    return static_cast<uint8_t>(std::clamp(scaled, 0, 255));
}

/// Tiling as a count of 256ths. 1 is 256 and 64 is 16384.
uint16_t tiling_256_of(double tiling) {
    const int scaled = static_cast<int>(tiling * 256.0 + 0.5);
    return static_cast<uint16_t>(std::clamp(scaled, 1, 16384));
}

/// The rgba8 picture installed under `name`, copied so a later install cannot move it.
///
/// An unknown name, or a picture that is not rgba8, leaves `owned` empty.
///
/// @param lookup the lookup
/// @param name the map's name; empty selects no picture
/// @param[out] owned the copied bytes
/// @return the picture, empty when the lookup has no such rgba8 texture
Picture copied_map(const Lookup& lookup, std::string_view name, std::vector<uint8_t>& owned) {
    owned.clear();
    Picture picture;
    if (name.empty())
        return picture;
    const ResolvedTexture resolved = lookup.texture(name, {});
    if (!resolved.enhanced || resolved.picture.format != PixelFormat::rgba8)
        return picture;
    owned.assign(resolved.picture.pixels.begin(), resolved.picture.pixels.end());
    picture.width = resolved.picture.width;
    picture.height = resolved.picture.height;
    picture.pixels = owned;
    picture.format = PixelFormat::rgba8;
    return picture;
}

/// Installs the manifest's suns.
///
/// @param manifest the manifest
/// @param source the pack id and priority
/// @param lookup the lookup
/// @param[out] error why a sun was not installed
/// @param notes where a refusal is noted and passed over; null stops at the first
/// @return true when every sun was installed, or each refusal was noted
bool install_suns(
    const packs::Manifest& manifest,
    AssetSource source,
    Lookup& lookup,
    std::string& error,
    std::vector<std::string>* notes
) {
    for (const packs::SunDecl& sun : manifest.suns) {
        const InstallResult result = lookup.install_sun(sun.map, sun.x, sun.y, sun.z, source);
        if (result.status == InstallStatus::refused) {
            error = "the pack's sun was not installed";
            if (notes == nullptr)
                return false;
            notes->push_back(pack_note(manifest.id, sun.map, error));
        }
    }
    return true;
}

/// Installs the manifest's materials and suns. Pictures are copied from textures already installed.
///
/// A map name that is not an installed rgba8 texture is an absent picture. The pack is refused
/// when a name cannot be stored.
///
/// @param manifest the manifest
/// @param source the pack id and priority
/// @param lookup the lookup
/// @param[out] error why a surface or a sun was not installed
/// @param notes where a refusal is noted and passed over; null stops at the first
/// @return true when every surface and sun was installed, or each refusal was noted
bool install_surfaces(
    const packs::Manifest& manifest,
    AssetSource source,
    Lookup& lookup,
    std::string& error,
    std::vector<std::string>* notes
) {
    for (const packs::MaterialDecl& material : manifest.materials) {
        std::vector<uint8_t> normal_bytes;
        std::vector<uint8_t> roughness_bytes;
        std::vector<uint8_t> emissive_bytes;
        std::vector<uint8_t> team_bytes;
        std::vector<uint8_t> base_bytes;
        DeclaredSurface declared;
        declared.normal = copied_map(lookup, material.normal, normal_bytes);
        declared.roughness = copied_map(lookup, material.roughness, roughness_bytes);
        declared.emissive = copied_map(lookup, material.emissive, emissive_bytes);
        declared.team_colour = copied_map(lookup, material.team_colour, team_bytes);
        declared.base = copied_map(lookup, material.base, base_bytes);
        declared.roughness_factor = scale_factor(material.roughness_factor);
        declared.metallic = scale_factor(material.metallic);
        declared.emissive_strength =
            scale_factor(material.emissive_strength / packs::max_emissive_strength);
        declared.base_colour =
            Colour{material.base_red, material.base_green, material.base_blue, material.base_alpha};
        declared.tiling_256 = tiling_256_of(material.tiling);
        declared.blend = material.blend;
        declared.two_sided = material.two_sided;
        declared.format = material.format;
        declared.frames = material.frames;
        declared.team_first = material.team_first;
        declared.team_count = material.team_count;
        declared.base_role = material.base_role;
        declared.normal_role = material.normal_role;
        declared.roughness_role = material.roughness_role;
        declared.emissive_role = material.emissive_role;
        declared.team_role = material.team_colour_role;
        const InstallResult result = lookup.install_declared(material.original, declared, source);
        if (result.status == InstallStatus::refused) {
            error = "the pack's material was not installed";
            if (notes == nullptr)
                return false;
            notes->push_back(
                pack_note(manifest.id, material.original, error + "; its picture is drawn plain")
            );
        }
    }
    if (!manifest.effects.empty()) {
        std::array<PictureEffectChoice, most_picture_effects> choices{};
        const std::size_t count = std::min(manifest.effects.size(), most_picture_effects);
        const std::span<const packs::EffectDecl> listed(manifest.effects.data(), count);
        std::size_t index = 0;
        for (const packs::EffectDecl& effect : listed) {
            choices[index].effect = effect.effect;
            choices[index].strength = scale_factor(effect.strength);
            ++index;
        }
        const InstallResult result = lookup.install_picture_effects(
            std::span<const PictureEffectChoice>(choices.data(), count), source
        );
        if (result.status == InstallStatus::refused) {
            error = "the pack's effects were not installed";
            if (notes == nullptr)
                return false;
            notes->push_back(pack_note(manifest.id, "effects", error));
        }
    } else {
        // A later install of this pack that names no list drops the one stored before.
        lookup.remove_picture_effects(source.pack_id);
    }
    return install_suns(manifest, source, lookup, error, notes);
}

/// Reads a folder's manifest.
///
/// @param folder the pack folder
/// @param[out] manifest the manifest
/// @param[out] error why it was not read
/// @return true when the manifest was read
bool read_manifest_file(const fs::path& folder, packs::Manifest& manifest, std::string& error) {
    fs::path manifest_path;
    if (!join_pack_file(folder, packs::manifest_file, manifest_path, error))
        return false;
    std::vector<uint8_t> manifest_bytes;
    if (!read_capped(manifest_path, packs::most_manifest_bytes, manifest_bytes, error)) {
        if (error == "a file in the pack is larger than it may be")
            error = "the manifest is larger than " +
                    std::to_string(packs::most_manifest_bytes / (1024 * 1024)) + " MiB";
        return false;
    }
    std::vector<packs::Problem> problems;
    if (!packs::read_manifest(manifest_bytes, manifest, problems)) {
        error = problems.empty() ? "the pack's manifest cannot be read"
                                 : packs::describe(problems.front());
        return false;
    }
    return true;
}

/// A folder's own name, as UTF-8.
///
/// @param folder the folder
/// @return the name
std::string leaf_name(const fs::path& folder) {
    const std::u8string leaf = folder.filename().u8string();
    return {leaf.begin(), leaf.end()};
}

/// Reads one pack folder's entry in the list.
///
/// @param folder the pack folder
/// @param playing_id the base game being played
/// @return the entry; `refused` says why when the manifest cannot be read
InstalledPack read_pack(const fs::path& folder, std::string_view playing_id) {
    InstalledPack pack;
    pack.folder = folder;
    try {
        if (read_manifest_file(folder, pack.manifest, pack.refused)) {
            pack.id = pack.manifest.id;
            pack.name = pack.manifest.name;
            pack.version = oa::formats::oamut::version_text(pack.manifest.version);
            pack.for_this_game = oa::formats::content_needs::package_game_refusal(
                                     pack.manifest.supported_games, playing_id
            )
                                     .empty();
            for (const packs::Asset& asset : pack.manifest.assets)
                if (asset.role == packs::AssetRole::model)
                    pack.models.push_back(asset.original);
            return pack;
        }
    } catch (const std::exception&) {
        pack.refused = "the pack folder could not be read";
    }
    pack.id = leaf_name(folder);
    return pack;
}

/// Reads a pack's shaders from their folders into a lookup. A shader that
/// cannot be read or checked is passed over alone, noted when `notes` is
/// given; the pack's other shaders, pictures and models still install.
///
/// @param folder the pack folder
/// @param manifest the manifest
/// @param source the pack id and priority
/// @param lookup the lookup
/// @param notes where a shader passed over is noted; may be null
void install_pack_shaders(
    const fs::path& folder,
    const packs::Manifest& manifest,
    const AssetSource& source,
    Lookup& lookup,
    std::vector<std::string>* notes
) {
    std::vector<shader_packs::Shader> shaders;
    for (const std::string& relative : manifest.shaders) {
        fs::path shader_folder;
        std::string error;
        shader_packs::Shader shader;
        if (join_pack_file(folder, relative, shader_folder, error) &&
            shader_packs::load_shader_folder(shader_folder, shader, error)) {
            shaders.push_back(std::move(shader));
            continue;
        }
        if (notes != nullptr)
            notes->push_back(
                pack_note(manifest.id, relative, error + "; the shader is passed over")
            );
    }
    // An empty list drops what an earlier install of the pack held.
    const InstallResult result = lookup.install_shaders(std::move(shaders), source);
    if (result.status == InstallStatus::refused && notes != nullptr)
        notes->push_back(
            pack_note(manifest.id, "shaders", "the pack's shaders were not installed")
        );
}

/// Installs one manifest's assets into a lookup.
///
/// With `notes`, an asset, surface or sun that cannot be installed is noted
/// and passed over, so the game keeps its own picture or model for that name
/// alone and the rest of the pack is installed. Without, the first stops the
/// pack.
///
/// @param folder the pack folder
/// @param manifest the manifest
/// @param lookup the lookup
/// @param[out] error why an asset was not installed
/// @param notes where a refusal is noted and passed over; null stops at the first
/// @param parts which parts are installed: with PackParts::models the models
///     and the pictures their surfaces name, and nothing else is opened;
///     with PackParts::suns the suns alone, and nothing is opened
/// @return true when every asset was installed, or each refusal was noted
bool install_manifest(
    const fs::path& folder,
    const packs::Manifest& manifest,
    Lookup& lookup,
    std::string& error,
    std::vector<std::string>* notes = nullptr,
    PackParts parts = PackParts::all
) {
    const AssetSource source{manifest.id, manifest.priority};
    if (parts == PackParts::suns)
        return install_suns(manifest, source, lookup, error, notes);
    const bool models_only = parts == PackParts::models;
    // A picture is one a model draws when a surface of a model names it.
    const auto drawn_by_a_model = [&](const packs::Asset& picture) {
        for (const packs::Asset& model : manifest.assets)
            if (model.role == packs::AssetRole::model)
                for (const packs::ModelSurface& surface : model.surfaces)
                    if (packs::archive_names_equal(surface.texture, picture.original))
                        return true;
        return false;
    };
    for (const packs::Asset& asset : manifest.assets) {
        if (models_only && asset.role != packs::AssetRole::model && !drawn_by_a_model(asset))
            continue;
        if (install_asset(folder, asset, source, lookup, error))
            continue;
        if (notes == nullptr)
            return false;
        notes->push_back(pack_note(
            manifest.id,
            asset.original,
            error + (asset.role == packs::AssetRole::model ? "; the game's own model is drawn"
                                                           : "; the game's own picture is drawn")
        ));
    }
    if (models_only)
        return true;
    if (!install_surfaces(manifest, source, lookup, error, notes))
        return false;
    install_pack_shaders(folder, manifest, source, lookup, notes);
    return true;
}

/// Loads one folder into a new lookup, without asking which game it is for.
///
/// @param folder the pack folder
/// @param[out] error why it was not loaded
/// @return the lookup, or null
std::unique_ptr<Lookup>
load_folder(const fs::path& folder, std::string& error, std::size_t installed_byte_cap) {
    try {
        packs::Manifest manifest;
        if (!read_manifest_file(folder, manifest, error))
            return nullptr;
        std::unique_ptr<Lookup> lookup = std::make_unique<Lookup>(installed_byte_cap);
        if (!lookup) {
            error = "the picture does not claim programmable materials";
            return nullptr;
        }
        if (!install_manifest(folder, manifest, *lookup, error))
            return nullptr;
        return lookup;
    } catch (const std::exception&) {
        error = "the pack folder could not be read";
        return nullptr;
    }
}

} // namespace

std::unique_ptr<Lookup> lookup_from_installed_folder(
    const fs::path& folder,
    bool programmable_materials,
    std::string& error,
    std::size_t installed_byte_cap
) {
    if (!programmable_materials) {
        error.clear();
        return nullptr;
    }
    error.clear();
    return load_folder(folder, error, installed_byte_cap);
}

std::vector<fs::path> installed_pack_folders(const fs::path& graphics, const fs::path& shaders) {
    std::vector<fs::path> installed;
    const auto collect = [&](const fs::path& root, std::string_view manifest) {
        std::error_code failed;
        fs::directory_iterator cursor(root, failed);
        const fs::directory_iterator end;
        for (; !failed && cursor != end; cursor.increment(failed)) {
            std::error_code kind;
            const auto& folder = cursor->path();
            // An interrupted installation may leave a staging or backup folder.
            if ((manifest == shader_packs::manifest_file &&
                 folder.filename().native().starts_with('.')) ||
                !fs::is_regular_file(folder / manifest, kind))
                continue;
            installed.push_back(folder);
        }
    };
    collect(graphics, packs::manifest_file);
    if (!shaders.empty())
        collect(shaders, shader_packs::manifest_file);
    std::sort(installed.begin(), installed.end());
    return installed;
}

bool shader_package_folder(const fs::path& folder) {
    std::error_code missing;
    return !fs::is_regular_file(folder / packs::manifest_file, missing) &&
           fs::is_regular_file(folder / shader_packs::manifest_file, missing);
}

std::vector<InstalledPack> installed_packs(
    const fs::path& graphics, std::string_view playing_id, std::span<const fs::path> carried
) {
    std::vector<InstalledPack> listed;
    if (!oa::formats::content_needs::known_base_game(playing_id))
        return listed;
    // A carried folder is read even without a manifest, so its line is written.
    for (const fs::path& folder : carried)
        if (!shader_package_folder(folder))
            listed.push_back(read_pack(folder, playing_id));
    for (const fs::path& folder : installed_pack_folders(graphics))
        listed.push_back(read_pack(folder, playing_id));
    return listed;
}

std::unique_ptr<Lookup> lookup_from_packs(
    std::vector<InstalledPack> listed,
    std::span<const fs::path> shader_folders,
    std::string_view playing_id,
    std::vector<std::string>* notes,
    PackParts parts,
    std::size_t installed_byte_cap
) {
    // An expansion, a profile id and an unknown id are not base games. No
    // shader folder is read for one: a shader package's games are not asked
    // of a game that is not known.
    if (!oa::formats::content_needs::known_base_game(playing_id))
        return make_lookup(true);
    try {
        std::unique_ptr<Lookup> lookup = std::make_unique<Lookup>(installed_byte_cap);
        std::vector<std::string> kept_notes;
        std::vector<std::string>& noted = notes != nullptr ? *notes : kept_notes;
        std::string error;
        for (InstalledPack& pack : listed) {
            // One pack that cannot be read is passed over; the others still draw.
            if (!pack.refused.empty())
                noted.push_back(pack_note(
                    pack.id, packs::manifest_file, pack.refused + "; the pack is not drawn"
                ));
            else if (pack.for_this_game)
                static_cast<void>(
                    install_manifest(pack.folder, pack.manifest, *lookup, error, &noted, parts)
                );
            // A manifest may name 32768 assets; it is not kept while the next pack's
            // pictures are read.
            pack = {};
        }
        std::vector<shader_packs::Shader> standalone;
        if (parts != PackParts::all)
            return lookup;
        for (const fs::path& folder : shader_folders) {
            shader_packs::Shader shader;
            error.clear();
            if (shader_packs::load_shader_folder(folder, shader, error, playing_id))
                standalone.push_back(std::move(shader));
            else if (!error.empty())
                noted.push_back("shader package " + leaf_name(folder) + ": " + error);
        }
        if (!standalone.empty()) {
            // One ordered list, first match first. A graphics pack id cannot
            // contain '@', even when a pack and a shader share a name.
            constexpr AssetSource packages{"@shaders", packs::max_priority + 1};
            std::stable_sort(
                standalone.begin(), standalone.end(), [](const auto& a, const auto& b) {
                    return a.manifest.id < b.manifest.id;
                }
            );
            static_cast<void>(lookup->install_shaders(std::move(standalone), packages));
        }
        return lookup;
    } catch (const std::exception&) {
        return nullptr;
    }
}

std::unique_ptr<Lookup> lookup_from_installed_folders(
    std::span<const fs::path> folders,
    bool programmable_materials,
    std::string_view playing_id,
    std::string& error,
    std::vector<std::string>* notes
) {
    if (!programmable_materials) {
        error.clear();
        return nullptr;
    }
    // An expansion, a profile id and an unknown id are not base games. The
    // folders are left unread: nothing in them is for a game this lookup plays.
    if (!oa::formats::content_needs::known_base_game(playing_id)) {
        error = "the game is not known";
        return make_lookup(true);
    }
    std::vector<InstalledPack> listed;
    std::vector<fs::path> shader_folders;
    for (const fs::path& folder : folders) {
        if (shader_package_folder(folder))
            shader_folders.push_back(folder);
        else
            listed.push_back(read_pack(folder, playing_id));
    }
    std::unique_ptr<Lookup> lookup =
        lookup_from_packs(std::move(listed), shader_folders, playing_id, notes);
    if (lookup)
        error.clear();
    else
        error = "the pack folder could not be read";
    return lookup;
}

} // namespace oa::present::materials
