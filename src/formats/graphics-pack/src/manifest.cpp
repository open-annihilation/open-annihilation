// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads oagfx.yaml. Every key the standard does not name is refused. Archive
// paths must already be in the stored form. The reader collects every problem
// and leaves the caller's manifest unchanged when any rule is broken.

#include "oa/formats/graphics_pack.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/content_needs.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/formats/oamod/package_keys.hpp"
#include "oa/formats/oamut/shared.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace oa::formats::graphics_pack {
namespace {

namespace oamod = oa::formats::oamod;
namespace shared = oa::formats::oamut::shared;

/// The top-level keys a manifest may hold.
constexpr std::string_view manifest_keys[]{
    "oagfx",
    "id",
    "name",
    "version",
    "author",
    "description",
    "priority",
    "supportedGames",
    "requiredExpansions",
    "licence",
    "requires",
    "homepage",
    "tags",
    "assets",
    "materials",
    "suns",
    "effects",
    "shaders",
};

/// The only key a requires block may hold.
constexpr std::array<std::string_view, 1> requires_keys{"engine"};

/// The keys an asset may hold. A model must not use the texture keys, nor a
/// texture the model keys.
constexpr std::array<std::string_view, 10> asset_keys{
    "original",
    "file",
    "role",
    "format",
    "width",
    "height",
    "frame",
    "team",
    "surfaces",
    "kept-pieces",
};

/// The keys a material may hold.
constexpr std::array<std::string_view, 17> material_keys{
    "original",
    "base",
    "normal",
    "roughness",
    "emissive",
    "team-colour",
    "base-colour",
    "roughness-factor",
    "metallic",
    "emissive-strength",
    "tiling",
    "blend",
    "two-sided",
    "format",
    "frames",
    "team-range",
    "map-role",
};

/// The keys a team range may hold.
constexpr std::array<std::string_view, 2> team_range_keys{"first", "count"};

/// The keys a map-role block may hold.
constexpr std::array<std::string_view, 5> map_role_keys{
    "base",
    "normal",
    "roughness",
    "emissive",
    "team-colour",
};

/// The texture keys a model must not carry.
constexpr std::array<std::string_view, 5> texture_only_keys{
    "format",
    "width",
    "height",
    "frame",
    "team",
};

/// The keys a texture must not carry.
constexpr std::array<std::string_view, 2> model_only_keys{"surfaces", "kept-pieces"};

/// The keys one surface of a model may hold.
constexpr std::array<std::string_view, 3> surface_keys{"material", "texture", "owner-colour"};

static_assert(std::size(manifest_keys) == 18);

/// The keys a sun may hold.
constexpr std::string_view sun_keys[]{"map", "direction"};

/// The keys one whole-picture effect may hold.
constexpr std::array<std::string_view, 2> effect_keys{"name", "strength"};

/// Tells whether a key is one of a list.
///
/// @param key the key
/// @param allowed the keys that may appear
/// @return true when `key` is one of them
bool listed(std::string_view key, std::span<const std::string_view> allowed) {
    for (const std::string_view known : allowed) {
        if (known == key)
            return true;
    }
    return false;
}

/// Joins a block path and a child key.
///
/// @param block the parent path
/// @param key the child key
/// @return the child path
std::string child_path(std::string_view block, std::string_view key) {
    return std::string{block} + "." + std::string{key};
}

/// Joins a list path and a 0-based index.
///
/// @param block the list path
/// @param index the index
/// @return the item path
std::string index_path(std::string_view block, std::size_t index) {
    return std::string{block} + "[" + std::to_string(index) + "]";
}

/// Reads a whole number, or reports that the value is not one.
///
/// @param node the value
/// @param path the value's path
/// @param message what to report when it is not a whole number
/// @param[out] value the number, when it was whole
/// @param[in,out] problems the problems
/// @return true when `value` was set
bool read_whole(
    const oamod::Node& node,
    const std::string& path,
    std::string message,
    int64_t& value,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::number || !oamod::integer_value(node.number, value)) {
        shared::add_problem(problems, node.position, path, std::move(message));
        return false;
    }
    return true;
}

/// Reads an archive path that is already in the stored form.
///
/// @param node the value
/// @param path the value's path
/// @param[out] stored the path, when it was already stored form
/// @param[in,out] problems the problems
/// @return true when `stored` was set
bool read_stored_name(
    const oamod::Node& node,
    const std::string& path,
    std::string& stored,
    std::vector<Problem>& problems
) {
    std::string canonical;
    if (node.kind != oamod::NodeKind::string || node.text.empty() ||
        !canonical_archive_name(node.text, canonical) || canonical != node.text) {
        shared::add_problem(
            problems,
            node.position,
            path,
            path + " must be an archive path in stored form: lower-case ASCII, '/' separators, "
                   "no leading slash, and no empty, '.' or '..' segment"
        );
        return false;
    }
    stored = node.text;
    return true;
}

/// Reads a package path of at most max_archive_name_bytes.
///
/// @param node the value
/// @param path the value's path
/// @param[out] file the path, when it passed
/// @param[in,out] problems the problems
/// @return true when `file` was set
bool read_package_file(
    const oamod::Node& node,
    const std::string& path,
    std::string& file,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::string) {
        shared::add_problem(
            problems,
            node.position,
            path,
            path + " must be a package path of 1 to " + std::to_string(max_archive_name_bytes) +
                " bytes"
        );
        return false;
    }
    // A colon is refused before any install joins this path onto a folder.
    if (node.text.find(':') != std::string::npos) {
        shared::add_problem(problems, node.position, path, path + " must not contain a colon");
        return false;
    }
    if (!shared::package_path(node.text) || node.text.size() > max_archive_name_bytes) {
        shared::add_problem(
            problems,
            node.position,
            path,
            path + " must be a package path of 1 to " + std::to_string(max_archive_name_bytes) +
                " bytes"
        );
        return false;
    }
    file = node.text;
    return true;
}

/// Hashes a package path as archive_names_equal compares one.
struct FoldedHash {
    std::size_t operator()(std::string_view name) const noexcept { return archive_name_hash(name); }
};

/// Compares two package paths, folding case and separators.
struct FoldedEqual {
    bool operator()(std::string_view left, std::string_view right) const noexcept {
        return archive_names_equal(left, right);
    }
};

/// What the assets read so far use: their files, folding case and
/// separators, and each one's original, role, frame and team. A long list is
/// checked in time that grows with its length, not its square.
struct UsedNames {
    std::unordered_set<std::string, FoldedHash, FoldedEqual> files{};
    std::unordered_set<std::string> identities{};
};

/// Where a manifest writes the texture of one model surface.
struct SurfaceTexture {
    oamod::TextPosition position{};
    std::string path{};    ///< the value's path
    std::string texture{}; ///< the name written
};

/// Tells whether a file path is already used, folding case and separators.
///
/// @param used what the assets read so far use
/// @param file the candidate
/// @return true when an earlier asset names the same path
bool file_used(const UsedNames& used, std::string_view file) {
    return used.files.contains(std::string(file));
}

/// The words that tell two assets apart: original, role, frame and team.
///
/// @param asset the asset
/// @return the words, joined so no two different assets share them
std::string asset_identity(const Asset& asset) {
    return asset.original + '\0' + std::to_string(static_cast<int>(asset.role)) + '\0' +
           std::to_string(asset.frame) + '\0' + std::to_string(asset.team);
}

/// Reads the name of a material or a piece.
///
/// @param node the value
/// @param path the value's path
/// @param[out] name the name, when it passed
/// @param[in,out] problems the problems
/// @return true when `name` was set
bool read_part_name(
    const oamod::Node& node,
    const std::string& path,
    std::string& name,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::string || node.text.empty() ||
        node.text.size() > most_part_name_bytes || shared::has_control(node.text, false)) {
        shared::add_problem(
            problems,
            node.position,
            path,
            path + " must be 1 to " + std::to_string(most_part_name_bytes) +
                " bytes with no control character"
        );
        return false;
    }
    name = node.text;
    return true;
}

/// Reads a model's list of surfaces or kept pieces, which is neither empty nor
/// longer than its limit.
///
/// @param list the value
/// @param path the value's path
/// @param key the key, as the message names it
/// @param most the most entries
/// @param[in,out] problems the problems
/// @param read_entry reads one entry, given its value and its path
/// @return true when the list and every entry passed
template <typename ReadEntry>
bool read_model_list(
    const oamod::Node& list,
    const std::string& path,
    std::string_view key,
    std::size_t most,
    std::vector<Problem>& problems,
    ReadEntry read_entry
) {
    const std::size_t before = problems.size();
    if (list.kind != oamod::NodeKind::sequence || list.children.empty() ||
        list.children.size() > most)
        shared::add_problem(
            problems,
            list.position,
            path,
            std::string{key} + " must be a list of 1 to " + std::to_string(most) +
                "; leave the key out for none"
        );
    else
        for (std::size_t index = 0; index < list.children.size(); ++index)
            read_entry(list.children[index], index_path(path, index));
    return problems.size() == before;
}

/// Reads one surface of a model and appends it.
///
/// @param node the surface
/// @param item the surface's path
/// @param[in,out] surfaces the surfaces read so far
/// @param[in,out] textures where each surface's texture is written, for check_surface_textures
/// @param[in,out] problems the problems
void read_surface(
    const oamod::Node& node,
    const std::string& item,
    std::vector<ModelSurface>& surfaces,
    std::vector<SurfaceTexture>& textures,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::mapping) {
        shared::add_problem(problems, node.position, item, item + " must be a mapping");
        return;
    }
    shared::refuse_unknown_keys(node, surface_keys, item, problems);
    ModelSurface surface;
    const std::string material_path = child_path(item, "material");
    if (const oamod::Node* material = oamod::find_entry(node, "material")) {
        if (read_part_name(*material, material_path, surface.material, problems) &&
            std::any_of(surfaces.begin(), surfaces.end(), [&](const ModelSurface& earlier) {
                return earlier.material == surface.material;
            }))
            shared::add_problem(
                problems, material->position, material_path, "material repeats an earlier surface"
            );
    } else {
        shared::add_problem(problems, node.position, material_path, "material is required");
    }
    const std::string texture_path = child_path(item, "texture");
    if (const oamod::Node* texture = oamod::find_entry(node, "texture")) {
        if (read_stored_name(*texture, texture_path, surface.texture, problems))
            textures.push_back(SurfaceTexture{texture->position, texture_path, surface.texture});
    } else {
        shared::add_problem(problems, node.position, texture_path, "texture is required");
    }
    if (const oamod::Node* owner = oamod::find_entry(node, "owner-colour")) {
        if (owner->kind != oamod::NodeKind::boolean)
            shared::add_problem(
                problems,
                owner->position,
                child_path(item, "owner-colour"),
                "owner-colour must be true or false"
            );
        else
            surface.owner_colour = owner->boolean;
    }
    surfaces.push_back(std::move(surface));
}

/// Reads a model's surfaces.
///
/// @param list the surfaces value
/// @param path the value's path
/// @param[out] surfaces the surfaces that passed
/// @param[in,out] textures where each surface's texture is written, for check_surface_textures
/// @param[in,out] problems the problems
/// @return true when every surface passed
bool read_surfaces(
    const oamod::Node& list,
    const std::string& path,
    std::vector<ModelSurface>& surfaces,
    std::vector<SurfaceTexture>& textures,
    std::vector<Problem>& problems
) {
    return read_model_list(
        list,
        path,
        "surfaces",
        most_surfaces,
        problems,
        [&](const oamod::Node& node, const std::string& item) {
            read_surface(node, item, surfaces, textures, problems);
        }
    );
}

/// Reads the pieces a model leaves as the player's own model has them.
///
/// @param list the kept-pieces value
/// @param path the value's path
/// @param[out] pieces the names that passed
/// @param[in,out] problems the problems
/// @return true when every name passed
bool read_kept_pieces(
    const oamod::Node& list,
    const std::string& path,
    std::vector<std::string>& pieces,
    std::vector<Problem>& problems
) {
    return read_model_list(
        list,
        path,
        "kept-pieces",
        most_kept_pieces,
        problems,
        [&](const oamod::Node& node, const std::string& item) {
            std::string piece;
            if (!read_part_name(node, item, piece, problems))
                return;
            if (std::any_of(pieces.begin(), pieces.end(), [&](const std::string& earlier) {
                    return base::text::iequals(earlier, piece);
                }))
                shared::add_problem(
                    problems, node.position, item, item + " repeats an earlier piece"
                );
            pieces.push_back(std::move(piece));
        }
    );
}

/// Refuses the keys that only an asset of the other role holds.
///
/// @param node the asset
/// @param path the asset's path
/// @param keys the other role's keys
/// @param role the other role, as a message names it
/// @param[in,out] problems the problems
/// @return true when the asset has none of them
bool refuse_keys_of(
    const oamod::Node& node,
    const std::string& path,
    std::span<const std::string_view> keys,
    std::string_view role,
    std::vector<Problem>& problems
) {
    bool none = true;
    for (const std::string_view key : keys) {
        if (const oamod::Node* extra = oamod::find_entry(node, key)) {
            shared::add_problem(
                problems,
                extra->position,
                child_path(path, key),
                std::string{key} + " is only a key of a " + std::string{role}
            );
            none = false;
        }
    }
    return none;
}

/// Checks that each model surface's texture is a picture of this pack.
///
/// @param textures where the surfaces' textures are written
/// @param id the pack's id
/// @param assets the pack's assets, all of them
/// @param[in,out] problems the problems
void check_surface_textures(
    const std::vector<SurfaceTexture>& textures,
    std::string_view id,
    const std::vector<Asset>& assets,
    std::vector<Problem>& problems
) {
    if (textures.empty())
        return;
    std::unordered_set<std::string_view> pictures;
    for (const Asset& asset : assets)
        if (asset.role == AssetRole::texture && asset.format == PixelFormat::rgba8 &&
            asset.frame < 0 && asset.team < 0)
            pictures.insert(asset.original);
    const std::string own = std::string{id} + "/";
    for (const SurfaceTexture& written : textures) {
        if (!written.texture.starts_with(own))
            shared::add_problem(
                problems, written.position, written.path, "texture must start with " + own
            );
        else if (!pictures.contains(written.texture))
            shared::add_problem(
                problems,
                written.position,
                written.path,
                "texture must be the original of an rgba8 texture of this pack with no frame or "
                "team"
            );
    }
}

/// Reads one asset and appends it when every field passed.
///
/// @param node the asset
/// @param index the asset's index in the list
/// @param[in,out] used what the assets accepted use, including this one when it passed
/// @param[in,out] surface_textures where each model surface's texture is written
/// @param[in,out] assets the assets that passed
/// @param[in,out] problems the problems
void read_asset(
    const oamod::Node& node,
    std::size_t index,
    UsedNames& used,
    std::vector<SurfaceTexture>& surface_textures,
    std::vector<Asset>& assets,
    std::vector<Problem>& problems
) {
    const std::string path = index_path("assets", index);
    if (node.kind != oamod::NodeKind::mapping) {
        shared::add_problem(problems, node.position, path, path + " must be a mapping");
        return;
    }
    shared::refuse_unknown_keys(node, asset_keys, path, problems);

    Asset asset;
    bool ok = true;
    if (const oamod::Node* original = oamod::find_entry(node, "original")) {
        if (!read_stored_name(*original, child_path(path, "original"), asset.original, problems))
            ok = false;
    } else {
        shared::add_problem(
            problems, node.position, child_path(path, "original"), "original is required"
        );
        ok = false;
    }

    if (const oamod::Node* file = oamod::find_entry(node, "file")) {
        if (!read_package_file(*file, child_path(path, "file"), asset.file, problems))
            ok = false;
        else if (file_used(used, asset.file)) {
            shared::add_problem(
                problems,
                file->position,
                child_path(path, "file"),
                "file names a path the pack already uses"
            );
            ok = false;
        }
    } else {
        shared::add_problem(problems, node.position, child_path(path, "file"), "file is required");
        ok = false;
    }

    bool texture = false;
    if (const oamod::Node* role = oamod::find_entry(node, "role")) {
        if (role->kind == oamod::NodeKind::string && role->text == "texture") {
            asset.role = AssetRole::texture;
            texture = true;
        } else if (role->kind == oamod::NodeKind::string && role->text == "model") {
            asset.role = AssetRole::model;
        } else {
            shared::add_problem(
                problems, role->position, child_path(path, "role"), "role must be texture or model"
            );
            ok = false;
        }
    } else {
        shared::add_problem(problems, node.position, child_path(path, "role"), "role is required");
        ok = false;
    }

    if (asset.role == AssetRole::model) {
        if (const oamod::Node* surfaces = oamod::find_entry(node, "surfaces"))
            ok = read_surfaces(
                     *surfaces,
                     child_path(path, "surfaces"),
                     asset.surfaces,
                     surface_textures,
                     problems
                 ) &&
                 ok;
        if (const oamod::Node* kept = oamod::find_entry(node, "kept-pieces"))
            ok = read_kept_pieces(
                     *kept, child_path(path, "kept-pieces"), asset.kept_pieces, problems
                 ) &&
                 ok;
    }
    if (!texture) {
        ok = refuse_keys_of(node, path, texture_only_keys, "texture", problems) && ok;
    } else {
        ok = refuse_keys_of(node, path, model_only_keys, "model", problems) && ok;
        if (const oamod::Node* format = oamod::find_entry(node, "format")) {
            const std::optional<PixelFormat> parsed = format->kind == oamod::NodeKind::string
                                                          ? pixel_format_named(format->text)
                                                          : std::nullopt;
            if (!parsed) {
                shared::add_problem(
                    problems,
                    format->position,
                    child_path(path, "format"),
                    "format must be rgba8, r8, rg8, rgba16 or palette8"
                );
                ok = false;
            } else {
                asset.format = *parsed;
            }
        }

        int64_t width = 0;
        int64_t height = 0;
        bool sized = true;
        if (const oamod::Node* width_node = oamod::find_entry(node, "width")) {
            if (!read_whole(
                    *width_node,
                    child_path(path, "width"),
                    "width must be a whole number from " + std::to_string(min_edge) + " to " +
                        std::to_string(max_edge),
                    width,
                    problems
                ) ||
                width < min_edge || width > max_edge) {
                if (width_node->kind == oamod::NodeKind::number) {
                    int64_t whole = 0;
                    if (oamod::integer_value(width_node->number, whole) &&
                        (whole < min_edge || whole > max_edge)) {
                        shared::add_problem(
                            problems,
                            width_node->position,
                            child_path(path, "width"),
                            "width must be a whole number from " + std::to_string(min_edge) +
                                " to " + std::to_string(max_edge)
                        );
                    }
                }
                sized = false;
            }
        } else {
            shared::add_problem(
                problems, node.position, child_path(path, "width"), "width is required"
            );
            sized = false;
        }
        if (const oamod::Node* height_node = oamod::find_entry(node, "height")) {
            if (!read_whole(
                    *height_node,
                    child_path(path, "height"),
                    "height must be a whole number from " + std::to_string(min_edge) + " to " +
                        std::to_string(max_edge),
                    height,
                    problems
                ) ||
                height < min_edge || height > max_edge) {
                if (height_node->kind == oamod::NodeKind::number) {
                    int64_t whole = 0;
                    if (oamod::integer_value(height_node->number, whole) &&
                        (whole < min_edge || whole > max_edge)) {
                        shared::add_problem(
                            problems,
                            height_node->position,
                            child_path(path, "height"),
                            "height must be a whole number from " + std::to_string(min_edge) +
                                " to " + std::to_string(max_edge)
                        );
                    }
                }
                sized = false;
            }
        } else {
            shared::add_problem(
                problems, node.position, child_path(path, "height"), "height is required"
            );
            sized = false;
        }
        if (!sized)
            ok = false;
        else {
            asset.width = static_cast<int32_t>(width);
            asset.height = static_cast<int32_t>(height);
            const uint64_t bytes = static_cast<uint64_t>(width) * static_cast<uint64_t>(height) *
                                   bytes_per_pixel_of(asset.format);
            if (bytes > max_texture_bytes) {
                shared::add_problem(
                    problems,
                    node.position,
                    path,
                    "width, height and format describe more than 256 MiB"
                );
                ok = false;
            }
        }

        if (const oamod::Node* frame = oamod::find_entry(node, "frame")) {
            int64_t value = 0;
            if (!read_whole(
                    *frame,
                    child_path(path, "frame"),
                    "frame must be a whole number from 0 to " + std::to_string(max_frame_index),
                    value,
                    problems
                ) ||
                value < 0 || value > max_frame_index) {
                if (frame->kind == oamod::NodeKind::number) {
                    int64_t whole = 0;
                    if (oamod::integer_value(frame->number, whole) &&
                        (whole < 0 || whole > max_frame_index)) {
                        shared::add_problem(
                            problems,
                            frame->position,
                            child_path(path, "frame"),
                            "frame must be a whole number from 0 to " +
                                std::to_string(max_frame_index)
                        );
                    }
                }
                ok = false;
            } else {
                asset.frame = static_cast<int32_t>(value);
            }
        }
        if (const oamod::Node* team = oamod::find_entry(node, "team")) {
            int64_t value = 0;
            if (!read_whole(
                    *team,
                    child_path(path, "team"),
                    "team must be a whole number from 0 to " + std::to_string(max_team_index),
                    value,
                    problems
                ) ||
                value < 0 || value > max_team_index) {
                if (team->kind == oamod::NodeKind::number) {
                    int64_t whole = 0;
                    if (oamod::integer_value(team->number, whole) &&
                        (whole < 0 || whole > max_team_index)) {
                        shared::add_problem(
                            problems,
                            team->position,
                            child_path(path, "team"),
                            "team must be a whole number from 0 to " +
                                std::to_string(max_team_index)
                        );
                    }
                }
                ok = false;
            } else {
                asset.team = static_cast<int32_t>(value);
            }
        }
    }

    if (ok && used.identities.contains(asset_identity(asset))) {
        shared::add_problem(
            problems, node.position, path, "original, role, frame and team repeat an earlier asset"
        );
        ok = false;
    }
    if (!ok)
        return;
    used.files.insert(asset.file);
    used.identities.insert(asset_identity(asset));
    assets.push_back(std::move(asset));
}

/// Reads a factor inside a closed range.
///
/// @param node the value
/// @param path the value's path
/// @param low the lowest accepted value
/// @param high the highest accepted value
/// @param[out] value the factor, when it was inside the range
/// @param[in,out] problems the problems
/// @return true when `value` was set
bool read_factor(
    const oamod::Node& node,
    const std::string& path,
    double low,
    double high,
    double& value,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::number) {
        shared::add_problem(
            problems, node.position, path, path + " must be a number from 0 to its limit"
        );
        return false;
    }
    const double parsed = oamod::number_to_double(node.number);
    if (parsed < low || parsed > high) {
        shared::add_problem(
            problems, node.position, path, path + " is outside the range the standard allows"
        );
        return false;
    }
    value = parsed;
    return true;
}

/// Reads one map name. An empty string is refused. An absent key is not an error.
///
/// @param node the material
/// @param key the map's key
/// @param path the material's path
/// @param[out] map the name, when the key was present and valid
/// @param[in,out] problems the problems
/// @return false when the key was present and refused
bool read_map(
    const oamod::Node& node,
    std::string_view key,
    const std::string& path,
    std::string& map,
    std::vector<Problem>& problems
) {
    const oamod::Node* value = oamod::find_entry(node, key);
    if (value == nullptr)
        return true;
    return read_stored_name(*value, child_path(path, key), map, problems);
}

/// Reads a material's team range. Both keys are required when the block is present.
///
/// @param node the team-range value
/// @param path the block's path
/// @param[in,out] material the material
/// @param[in,out] problems the problems
/// @return true when the range was stored
bool read_team_range(
    const oamod::Node& node,
    const std::string& path,
    MaterialDecl& material,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::mapping) {
        shared::add_problem(
            problems, node.position, path, path + " must be a mapping of first and count"
        );
        return false;
    }
    shared::refuse_unknown_keys(node, team_range_keys, path, problems);
    int64_t first = 0;
    int64_t count = 0;
    bool ok = true;
    if (const oamod::Node* first_node = oamod::find_entry(node, "first")) {
        if (!read_whole(
                *first_node,
                child_path(path, "first"),
                "first must be a whole number from 0 to " + std::to_string(max_team_first),
                first,
                problems
            ) ||
            first < 0 || first > max_team_first) {
            if (first_node->kind == oamod::NodeKind::number) {
                int64_t whole = 0;
                if (oamod::integer_value(first_node->number, whole) &&
                    (whole < 0 || whole > max_team_first)) {
                    shared::add_problem(
                        problems,
                        first_node->position,
                        child_path(path, "first"),
                        "first must be a whole number from 0 to " + std::to_string(max_team_first)
                    );
                }
            }
            ok = false;
        }
    } else {
        shared::add_problem(
            problems, node.position, child_path(path, "first"), "first is required"
        );
        ok = false;
    }
    if (const oamod::Node* count_node = oamod::find_entry(node, "count")) {
        if (!read_whole(
                *count_node,
                child_path(path, "count"),
                "count must be a whole number from 1 to " + std::to_string(max_team_span),
                count,
                problems
            ) ||
            count < 1 || count > max_team_span) {
            if (count_node->kind == oamod::NodeKind::number) {
                int64_t whole = 0;
                if (oamod::integer_value(count_node->number, whole) &&
                    (whole < 1 || whole > max_team_span)) {
                    shared::add_problem(
                        problems,
                        count_node->position,
                        child_path(path, "count"),
                        "count must be a whole number from 1 to " + std::to_string(max_team_span)
                    );
                }
            }
            ok = false;
        }
    } else {
        shared::add_problem(
            problems, node.position, child_path(path, "count"), "count is required"
        );
        ok = false;
    }
    if (ok && first + count > max_team_span) {
        shared::add_problem(
            problems,
            node.position,
            path,
            "first + count must be at most " + std::to_string(max_team_span)
        );
        ok = false;
    }
    if (!ok)
        return false;
    material.team_first = static_cast<int32_t>(first);
    material.team_count = static_cast<int32_t>(count);
    return true;
}

/// Reads one map role and stores it on the matching field.
///
/// @param node the role value
/// @param key which map
/// @param path the material's path
/// @param[in,out] material the material
/// @param[in,out] problems the problems
/// @return true when the role was stored
bool read_one_role(
    const oamod::Node& node,
    std::string_view key,
    const std::string& path,
    MaterialDecl& material,
    std::vector<Problem>& problems
) {
    const std::optional<MapRole> role =
        node.kind == oamod::NodeKind::string ? map_role_named(node.text) : std::nullopt;
    if (!role) {
        shared::add_problem(
            problems,
            node.position,
            child_path(path, key),
            std::string{key} + " must be colour or data"
        );
        return false;
    }
    if (key == "base")
        material.base_role = *role;
    else if (key == "normal")
        material.normal_role = *role;
    else if (key == "roughness")
        material.roughness_role = *role;
    else if (key == "emissive")
        material.emissive_role = *role;
    else
        material.team_colour_role = *role;
    return true;
}

/// Reads one sun and appends it when every field passed.
///
/// @param node the sun
/// @param index the sun's index
/// @param[in,out] suns the suns that passed
/// @param[in,out] problems the problems
void read_sun(
    const oamod::Node& node,
    std::size_t index,
    std::vector<SunDecl>& suns,
    std::vector<Problem>& problems
) {
    const std::string path = index_path("suns", index);
    if (node.kind != oamod::NodeKind::mapping) {
        shared::add_problem(problems, node.position, path, path + " must be a mapping");
        return;
    }
    shared::refuse_unknown_keys(node, sun_keys, path, problems);

    SunDecl sun;
    bool ok = true;
    if (const oamod::Node* map = oamod::find_entry(node, "map")) {
        if (!read_stored_name(*map, child_path(path, "map"), sun.map, problems))
            ok = false;
    } else {
        shared::add_problem(problems, node.position, child_path(path, "map"), "map is required");
        ok = false;
    }

    if (const oamod::Node* direction = oamod::find_entry(node, "direction")) {
        const std::string direction_path = child_path(path, "direction");
        if (direction->kind != oamod::NodeKind::sequence || direction->children.size() != 3) {
            shared::add_problem(
                problems,
                direction->position,
                direction_path,
                "direction must be three whole numbers from 0 to 255"
            );
            ok = false;
        } else {
            uint8_t channels[3] = {128, 128, 128};
            for (std::size_t channel = 0; channel < 3; ++channel) {
                int64_t value = 0;
                const std::string channel_path = index_path(direction_path, channel);
                if (!read_whole(
                        direction->children[channel],
                        channel_path,
                        "direction must be three whole numbers from 0 to 255",
                        value,
                        problems
                    ) ||
                    value < 0 || value > 255) {
                    shared::add_problem(
                        problems,
                        direction->children[channel].position,
                        channel_path,
                        "direction must be three whole numbers from 0 to 255"
                    );
                    ok = false;
                } else {
                    channels[channel] = static_cast<uint8_t>(value);
                }
            }
            if (ok) {
                sun.x = channels[0];
                sun.y = channels[1];
                sun.z = channels[2];
            }
        }
    } else {
        shared::add_problem(
            problems, node.position, child_path(path, "direction"), "direction is required"
        );
        ok = false;
    }
    if (ok)
        suns.push_back(std::move(sun));
}

/// The effect a name selects, or nothing when the name is not in the fixed list.
///
/// @param name the name
/// @return the effect, or nothing
std::optional<PictureEffect> effect_named(std::string_view name) {
    if (name == "vignette")
        return PictureEffect::vignette;
    if (name == "warm")
        return PictureEffect::warm;
    if (name == "cool")
        return PictureEffect::cool;
    if (name == "mono")
        return PictureEffect::mono;
    if (name == "sharpen")
        return PictureEffect::sharpen;
    return std::nullopt;
}

/// Reads one whole-picture effect and appends it when every field passed.
///
/// A key that is not `name` or `strength` is an unknown parameter. A name
/// outside the fixed list is refused, and so is a second copy of one name.
///
/// @param node the effect
/// @param index the effect's index
/// @param[in,out] effects the effects that passed
/// @param[in,out] problems the problems
void read_effect(
    const oamod::Node& node,
    std::size_t index,
    std::vector<EffectDecl>& effects,
    std::vector<Problem>& problems
) {
    const std::string path = index_path("effects", index);
    if (node.kind != oamod::NodeKind::mapping) {
        shared::add_problem(problems, node.position, path, path + " must be a mapping");
        return;
    }
    for (const oamod::Node& child : node.children) {
        const std::string key = child.key.text;
        if (child.key.kind == oamod::KeyKind::string && listed(key, effect_keys))
            continue;
        shared::add_problem(
            problems, child.position, child_path(path, key), "unknown parameter '" + key + "'"
        );
    }

    EffectDecl effect;
    bool ok = true;
    if (const oamod::Node* name = oamod::find_entry(node, "name")) {
        const std::string name_path = child_path(path, "name");
        const std::optional<PictureEffect> parsed =
            name->kind == oamod::NodeKind::string ? effect_named(name->text) : std::nullopt;
        if (!parsed) {
            shared::add_problem(
                problems,
                name->position,
                name_path,
                "effect must be vignette, warm, cool, mono or sharpen"
            );
            ok = false;
        } else {
            for (const EffectDecl& earlier : effects) {
                if (earlier.effect == *parsed) {
                    shared::add_problem(
                        problems, name->position, name_path, "effect is already named"
                    );
                    ok = false;
                    break;
                }
            }
            effect.effect = *parsed;
        }
    } else {
        shared::add_problem(problems, node.position, child_path(path, "name"), "name is required");
        ok = false;
    }

    if (const oamod::Node* strength = oamod::find_entry(node, "strength")) {
        if (!read_factor(*strength, child_path(path, "strength"), 0, 1, effect.strength, problems))
            ok = false;
    }
    if (ok)
        effects.push_back(effect);
}

/// Reads one material and appends it when every field passed.
///
/// @param node the material
/// @param index the material's index
/// @param[in,out] materials the materials that passed
/// @param[in,out] problems the problems
void read_material(
    const oamod::Node& node,
    std::size_t index,
    std::vector<MaterialDecl>& materials,
    std::vector<Problem>& problems
) {
    const std::string path = index_path("materials", index);
    if (node.kind != oamod::NodeKind::mapping) {
        shared::add_problem(problems, node.position, path, path + " must be a mapping");
        return;
    }
    shared::refuse_unknown_keys(node, material_keys, path, problems);

    MaterialDecl material;
    bool ok = true;
    if (const oamod::Node* original = oamod::find_entry(node, "original")) {
        if (!read_stored_name(*original, child_path(path, "original"), material.original, problems))
            ok = false;
    } else {
        shared::add_problem(
            problems, node.position, child_path(path, "original"), "original is required"
        );
        ok = false;
    }

    ok = read_map(node, "base", path, material.base, problems) && ok;
    ok = read_map(node, "normal", path, material.normal, problems) && ok;
    ok = read_map(node, "roughness", path, material.roughness, problems) && ok;
    ok = read_map(node, "emissive", path, material.emissive, problems) && ok;
    ok = read_map(node, "team-colour", path, material.team_colour, problems) && ok;

    if (const oamod::Node* colour = oamod::find_entry(node, "base-colour")) {
        const std::string colour_path = child_path(path, "base-colour");
        if (colour->kind != oamod::NodeKind::sequence || colour->children.size() != 4) {
            shared::add_problem(
                problems,
                colour->position,
                colour_path,
                "base-colour must be four whole numbers from 0 to 255"
            );
            ok = false;
        } else {
            uint8_t channels[4] = {};
            bool channels_ok = true;
            for (std::size_t channel = 0; channel < 4; ++channel) {
                int64_t value = 0;
                const std::string channel_path = index_path(colour_path, channel);
                if (!read_whole(
                        colour->children[channel],
                        channel_path,
                        "base-colour must be four whole numbers from 0 to 255",
                        value,
                        problems
                    ) ||
                    value < 0 || value > 255) {
                    if (colour->children[channel].kind == oamod::NodeKind::number) {
                        int64_t whole = 0;
                        if (oamod::integer_value(colour->children[channel].number, whole) &&
                            (whole < 0 || whole > 255)) {
                            shared::add_problem(
                                problems,
                                colour->children[channel].position,
                                channel_path,
                                "base-colour must be four whole numbers from 0 to 255"
                            );
                        }
                    }
                    channels_ok = false;
                } else {
                    channels[channel] = static_cast<uint8_t>(value);
                }
            }
            if (!channels_ok)
                ok = false;
            else {
                material.base_red = channels[0];
                material.base_green = channels[1];
                material.base_blue = channels[2];
                material.base_alpha = channels[3];
            }
        }
    }

    if (const oamod::Node* factor = oamod::find_entry(node, "roughness-factor")) {
        if (!read_factor(
                *factor,
                child_path(path, "roughness-factor"),
                0,
                1,
                material.roughness_factor,
                problems
            ))
            ok = false;
    }
    if (const oamod::Node* factor = oamod::find_entry(node, "metallic")) {
        if (!read_factor(*factor, child_path(path, "metallic"), 0, 1, material.metallic, problems))
            ok = false;
    }
    if (const oamod::Node* factor = oamod::find_entry(node, "emissive-strength")) {
        if (!read_factor(
                *factor,
                child_path(path, "emissive-strength"),
                0,
                max_emissive_strength,
                material.emissive_strength,
                problems
            ))
            ok = false;
    }
    if (const oamod::Node* factor = oamod::find_entry(node, "tiling")) {
        const std::string tiling_path = child_path(path, "tiling");
        if (factor->kind != oamod::NodeKind::number) {
            shared::add_problem(
                problems,
                factor->position,
                tiling_path,
                "tiling must be greater than 0 and at most 64"
            );
            ok = false;
        } else {
            const double parsed = oamod::number_to_double(factor->number);
            if (parsed <= 0 || parsed > max_tiling) {
                shared::add_problem(
                    problems,
                    factor->position,
                    tiling_path,
                    "tiling must be greater than 0 and at most 64"
                );
                ok = false;
            } else {
                material.tiling = parsed;
            }
        }
    }

    if (const oamod::Node* blend = oamod::find_entry(node, "blend")) {
        const std::optional<Blend> parsed =
            blend->kind == oamod::NodeKind::string ? blend_named(blend->text) : std::nullopt;
        if (!parsed) {
            shared::add_problem(
                problems,
                blend->position,
                child_path(path, "blend"),
                "blend must be opaque, cutout, alpha or additive"
            );
            ok = false;
        } else {
            material.blend = *parsed;
        }
    }
    if (const oamod::Node* sided = oamod::find_entry(node, "two-sided")) {
        if (sided->kind != oamod::NodeKind::boolean) {
            shared::add_problem(
                problems,
                sided->position,
                child_path(path, "two-sided"),
                "two-sided must be true or false"
            );
            ok = false;
        } else {
            material.two_sided = sided->boolean;
        }
    }
    if (const oamod::Node* format = oamod::find_entry(node, "format")) {
        const std::optional<PixelFormat> parsed = format->kind == oamod::NodeKind::string
                                                      ? pixel_format_named(format->text)
                                                      : std::nullopt;
        if (!parsed) {
            shared::add_problem(
                problems,
                format->position,
                child_path(path, "format"),
                "format must be rgba8, r8, rg8, rgba16 or palette8"
            );
            ok = false;
        } else {
            material.format = *parsed;
        }
    }
    if (const oamod::Node* frames = oamod::find_entry(node, "frames")) {
        int64_t value = 0;
        if (!read_whole(
                *frames,
                child_path(path, "frames"),
                "frames must be a whole number from 1 to " + std::to_string(max_animation_frames),
                value,
                problems
            ) ||
            value < 1 || value > max_animation_frames) {
            if (frames->kind == oamod::NodeKind::number) {
                int64_t whole = 0;
                if (oamod::integer_value(frames->number, whole) &&
                    (whole < 1 || whole > max_animation_frames)) {
                    shared::add_problem(
                        problems,
                        frames->position,
                        child_path(path, "frames"),
                        "frames must be a whole number from 1 to " +
                            std::to_string(max_animation_frames)
                    );
                }
            }
            ok = false;
        } else {
            material.frames = static_cast<int32_t>(value);
        }
    }
    if (const oamod::Node* range = oamod::find_entry(node, "team-range")) {
        if (!read_team_range(*range, child_path(path, "team-range"), material, problems))
            ok = false;
    }
    if (const oamod::Node* roles = oamod::find_entry(node, "map-role")) {
        const std::string roles_path = child_path(path, "map-role");
        if (roles->kind != oamod::NodeKind::mapping) {
            shared::add_problem(
                problems, roles->position, roles_path, "map-role must be a mapping"
            );
            ok = false;
        } else {
            shared::refuse_unknown_keys(*roles, map_role_keys, roles_path, problems);
            for (const std::string_view key : map_role_keys) {
                if (const oamod::Node* role = oamod::find_entry(*roles, key)) {
                    if (!read_one_role(*role, key, roles_path, material, problems))
                        ok = false;
                }
            }
        }
    }

    if (ok) {
        for (const MaterialDecl& earlier : materials) {
            if (earlier.original == material.original) {
                shared::add_problem(
                    problems, node.position, path, "original repeats an earlier material"
                );
                ok = false;
                break;
            }
        }
    }
    if (ok)
        materials.push_back(std::move(material));
}

/// Reads supportedGames and requiredExpansions with the shared package reader.
///
/// Leaving supportedGames out means totala. requires.base is not a key of
/// this manifest, so the requires block is not offered as a base.
///
/// @param root the document
/// @param[out] manifest the manifest
/// @param[in,out] problems the problems
void read_content_needs(
    const oamod::Node& root, Manifest& manifest, std::vector<Problem>& problems
) {
    namespace needs = oa::formats::content_needs;
    needs::ContentNeeds read;
    std::vector<oamod::KeyProblem> found;
    needs::read_content_needs(root, nullptr, needs::GamesWhenOmitted::default_game, read, found);
    for (const oamod::KeyProblem& problem : found)
        shared::add_problem(problems, problem.position, problem.path, problem.message);
    manifest.supported_games = std::move(read.supported_games);
    manifest.required_expansions = std::move(read.required_expansions);
}

/// Reads the required licence text.
///
/// @param root the document
/// @param[out] manifest the manifest
/// @param[in,out] problems the problems
void read_licence(const oamod::Node& root, Manifest& manifest, std::vector<Problem>& problems) {
    const oamod::Node* licence = oamod::find_entry(root, "licence");
    if (licence == nullptr) {
        shared::add_problem(problems, root.position, "licence", "licence is required");
        return;
    }
    if (licence->kind != oamod::NodeKind::string) {
        shared::add_problem(problems, licence->position, "licence", "licence must be a string");
        return;
    }
    if (licence->text.empty() || licence->text.size() > most_licence_bytes) {
        shared::add_problem(
            problems,
            licence->position,
            "licence",
            "licence must be 1 to " + std::to_string(most_licence_bytes) + " bytes"
        );
    }
    if (shared::has_control(licence->text, true)) {
        shared::add_problem(
            problems,
            licence->position,
            "licence",
            "licence must not contain a control character other than a line feed"
        );
    }
    if (!licence->text.empty() && licence->text.size() <= most_licence_bytes &&
        !shared::has_control(licence->text, true))
        manifest.licence = licence->text;
}

/// Reads the header and every block into a fresh manifest.
///
/// @param root the document
/// @param[out] manifest the manifest
/// @param[in,out] problems the problems
void read_document_manifest(
    const oamod::Node& root, Manifest& manifest, std::vector<Problem>& problems
) {
    for (const oamod::Node& entry : root.children) {
        if (entry.key.kind == oamod::KeyKind::string && listed(entry.key.text, manifest_keys))
            continue;
        shared::add_problem(
            problems, entry.position, entry.key.text, entry.key.text + " is not a key of oagfx.yaml"
        );
    }

    const oamod::Node* format = oamod::find_entry(root, "oagfx");
    int64_t format_number = 0;
    if (format == nullptr || format->kind != oamod::NodeKind::number || !format->number.integer ||
        !oamod::integer_value(format->number, format_number) || format_number != format_version) {
        shared::add_problem(
            problems,
            format != nullptr ? format->position : root.position,
            "oagfx",
            "oagfx must be 1"
        );
    } else {
        manifest.format = format_number;
    }

    const oamod::Node* id = oamod::find_entry(root, "id");
    if (id == nullptr || id->kind != oamod::NodeKind::string || !oamut::mutator_id(id->text)) {
        shared::add_problem(
            problems,
            id != nullptr ? id->position : root.position,
            "id",
            "id must be 1 to " + std::to_string(most_id_bytes) + " bytes of lower-case kebab-case"
        );
    } else {
        manifest.id = id->text;
    }

    if (const oamod::Node* name = oamod::find_entry(root, "name")) {
        if (name->kind != oamod::NodeKind::string || name->text.empty() ||
            name->text.size() > most_name_bytes || shared::has_control(name->text, false)) {
            shared::add_problem(
                problems,
                name->position,
                "name",
                "name must be 1 to " + std::to_string(most_name_bytes) +
                    " bytes with no control character"
            );
        } else {
            manifest.name = name->text;
        }
    } else {
        shared::add_problem(problems, root.position, "name", "name is required");
    }

    if (const oamod::Node* version = oamod::find_entry(root, "version")) {
        if (version->kind == oamod::NodeKind::number ||
            (version->kind == oamod::NodeKind::string && !version->quoted)) {
            shared::add_problem(
                problems, version->position, "version", "write the version in quotes, as \"1.0\""
            );
        } else if (version->kind != oamod::NodeKind::string) {
            shared::add_problem(problems, version->position, "version", "version must be a string");
        } else {
            const std::optional<oamut::Version> parsed = oamut::parse_version(version->text);
            if (!parsed) {
                shared::add_problem(
                    problems,
                    version->position,
                    "version",
                    "version must be a mutator version, such as \"1.0\""
                );
            } else {
                manifest.version = *parsed;
            }
        }
    } else {
        shared::add_problem(problems, root.position, "version", "version is required");
    }

    if (const oamod::Node* author = oamod::find_entry(root, "author"))
        shared::read_author(*author, manifest.author, problems);
    else
        shared::add_problem(problems, root.position, "author", "author is required");

    if (const oamod::Node* description = oamod::find_entry(root, "description")) {
        if (description->kind != oamod::NodeKind::string) {
            shared::add_problem(
                problems, description->position, "description", "description must be a string"
            );
        } else {
            if (description->text.empty() || description->text.size() > most_description_bytes) {
                shared::add_problem(
                    problems,
                    description->position,
                    "description",
                    "description must be 1 to " + std::to_string(most_description_bytes) + " bytes"
                );
            }
            if (shared::has_control(description->text, true)) {
                shared::add_problem(
                    problems,
                    description->position,
                    "description",
                    "description must not contain a control character other than a line feed"
                );
            }
            if (!description->text.empty() && description->text.size() <= most_description_bytes &&
                !shared::has_control(description->text, true))
                manifest.description = description->text;
        }
    }

    if (const oamod::Node* priority = oamod::find_entry(root, "priority")) {
        int64_t value = 0;
        if (!read_whole(
                *priority,
                "priority",
                "priority must be a whole number from " + std::to_string(min_priority) + " to " +
                    std::to_string(max_priority),
                value,
                problems
            ) ||
            value < min_priority || value > max_priority) {
            if (priority->kind == oamod::NodeKind::number) {
                int64_t whole = 0;
                if (oamod::integer_value(priority->number, whole) &&
                    (whole < min_priority || whole > max_priority)) {
                    shared::add_problem(
                        problems,
                        priority->position,
                        "priority",
                        "priority must be a whole number from " + std::to_string(min_priority) +
                            " to " + std::to_string(max_priority)
                    );
                }
            }
        } else {
            manifest.priority = static_cast<int32_t>(value);
        }
    }

    read_content_needs(root, manifest, problems);
    read_licence(root, manifest, problems);

    const oamod::Node* requires_node = oamod::find_entry(root, "requires");
    const oamod::Node* requires_block = nullptr;
    if (requires_node != nullptr) {
        if (requires_node->kind != oamod::NodeKind::mapping) {
            shared::add_problem(
                problems,
                requires_node->position,
                "requires",
                "requires must be a mapping of engine"
            );
        } else {
            requires_block = requires_node;
            shared::refuse_unknown_keys(*requires_node, requires_keys, "requires", problems);
        }
    }

    oamod::PackageKeys keys;
    std::vector<oamod::KeyProblem> key_problems;
    oamod::read_package_keys(root, requires_block, keys, key_problems);
    bool tags_broken = false;
    for (const oamod::KeyProblem& problem : key_problems) {
        if (problem.path == "tags" || problem.path.rfind("tags[", 0) == 0)
            tags_broken = true;
        shared::add_problem(problems, problem.position, problem.path, problem.message);
    }
    manifest.homepage = std::move(keys.homepage);
    manifest.requires_engine = std::move(keys.requires_engine);
    if (const oamod::Node* tags = oamod::find_entry(root, "tags")) {
        if (!tags_broken && keys.tags.size() > most_tags) {
            shared::add_problem(
                problems,
                tags->position,
                "tags",
                "tags lists " + std::to_string(keys.tags.size()) + " tags; at most " +
                    std::to_string(most_tags)
            );
        } else if (!tags_broken) {
            manifest.tags = std::move(keys.tags);
        }
    }

    UsedNames used;
    std::vector<SurfaceTexture> surface_textures;
    if (const oamod::Node* assets = oamod::find_entry(root, "assets")) {
        if (assets->kind != oamod::NodeKind::sequence) {
            shared::add_problem(problems, assets->position, "assets", "assets must be a list");
        } else {
            if (assets->children.size() > most_assets) {
                shared::add_problem(
                    problems,
                    assets->position,
                    "assets",
                    "assets lists " + std::to_string(assets->children.size()) +
                        " assets; at most " + std::to_string(most_assets)
                );
            }
            for (std::size_t index = 0; index < assets->children.size() && index < most_assets;
                 ++index)
                read_asset(
                    assets->children[index],
                    index,
                    used,
                    surface_textures,
                    manifest.assets,
                    problems
                );
            // A refused asset may be the picture a surface names, so the
            // names are checked once every asset and the id have passed.
            if (manifest.assets.size() == assets->children.size() && !manifest.id.empty())
                check_surface_textures(surface_textures, manifest.id, manifest.assets, problems);
        }
    }

    if (const oamod::Node* materials = oamod::find_entry(root, "materials")) {
        if (materials->kind != oamod::NodeKind::sequence) {
            shared::add_problem(
                problems, materials->position, "materials", "materials must be a list"
            );
        } else {
            if (materials->children.size() > most_materials) {
                shared::add_problem(
                    problems,
                    materials->position,
                    "materials",
                    "materials lists " + std::to_string(materials->children.size()) +
                        " materials; at most " + std::to_string(most_materials)
                );
            }
            for (std::size_t index = 0;
                 index < materials->children.size() && index < most_materials;
                 ++index)
                read_material(materials->children[index], index, manifest.materials, problems);
        }
    }

    if (const oamod::Node* suns = oamod::find_entry(root, "suns")) {
        if (suns->kind != oamod::NodeKind::sequence) {
            shared::add_problem(problems, suns->position, "suns", "suns must be a list");
        } else {
            if (suns->children.size() > most_suns) {
                shared::add_problem(
                    problems,
                    suns->position,
                    "suns",
                    "suns lists " + std::to_string(suns->children.size()) + " suns; at most " +
                        std::to_string(most_suns)
                );
            }
            for (std::size_t index = 0; index < suns->children.size() && index < most_suns; ++index)
                read_sun(suns->children[index], index, manifest.suns, problems);
        }
    }

    if (const oamod::Node* effects = oamod::find_entry(root, "effects")) {
        if (effects->kind != oamod::NodeKind::sequence) {
            shared::add_problem(problems, effects->position, "effects", "effects must be a list");
        } else if (effects->children.empty()) {
            shared::add_problem(
                problems, effects->position, "effects", "effects names nothing; leave the key out"
            );
        } else {
            if (effects->children.size() > most_picture_effects) {
                shared::add_problem(
                    problems,
                    effects->position,
                    "effects",
                    "effects lists " + std::to_string(effects->children.size()) +
                        " effects; at most " + std::to_string(most_picture_effects)
                );
            }
            for (std::size_t index = 0;
                 index < effects->children.size() && index < most_picture_effects;
                 ++index)
                read_effect(effects->children[index], index, manifest.effects, problems);
        }
    }

    if (const oamod::Node* shaders = oamod::find_entry(root, "shaders")) {
        if (shaders->kind != oamod::NodeKind::sequence || shaders->children.empty()) {
            shared::add_problem(
                problems,
                shaders->position,
                "shaders",
                "shaders must be a list of shader folders; leave the key out for none"
            );
        } else if (shaders->children.size() > most_shaders) {
            shared::add_problem(
                problems,
                shaders->position,
                "shaders",
                "shaders lists " + std::to_string(shaders->children.size()) + " folders; at most " +
                    std::to_string(most_shaders)
            );
        } else {
            UsedNames folders;
            for (std::size_t index = 0; index < shaders->children.size(); ++index) {
                const oamod::Node& item = shaders->children[index];
                const std::string path = index_path("shaders", index);
                std::string folder;
                if (!read_package_file(item, path, folder, problems))
                    continue;
                if (file_used(used, folder) || file_used(folders, folder)) {
                    shared::add_problem(
                        problems, item.position, path, path + " names a path the pack already uses"
                    );
                    continue;
                }
                folders.files.insert(folder);
                manifest.shaders.push_back(std::move(folder));
            }
        }
    }
}

} // namespace

bool read_manifest(
    std::span<const uint8_t> bytes, Manifest& manifest, std::vector<Problem>& problems
) {
    oamod::Node root;
    oamod::ReadError error{};
    std::vector<Problem> found;
    if (!oamod::read_document(
            bytes, root, error, oamod::ReadLimits{most_manifest_bytes, most_manifest_values}
        )) {
        const uint32_t line = error.position.line == 0 ? 1 : error.position.line;
        const uint32_t column = error.position.column == 0 ? 1 : error.position.column;
        std::string message = oamod::rule_message(error.rule);
        if (error.rule == oamod::Rule::too_large)
            message = "the text is longer than " +
                      std::to_string(most_manifest_bytes / (1024 * 1024)) + " MiB";
        else if (error.rule == oamod::Rule::too_many_nodes)
            message =
                "the document holds more than " + std::to_string(most_manifest_values) + " values";
        found.push_back(Problem{line, column, "document", std::move(message)});
    } else {
        Manifest read;
        read_document_manifest(root, read, found);
        if (found.empty()) {
            manifest = std::move(read);
            return true;
        }
    }
    problems.insert(problems.end(), found.begin(), found.end());
    return false;
}

std::string describe(const Problem& problem) {
    return std::string{manifest_file} + ":" + std::to_string(problem.line) + ":" +
           std::to_string(problem.column) + ": " + problem.key + ": " + problem.message;
}

} // namespace oa::formats::graphics_pack
