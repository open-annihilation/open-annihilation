// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A graphics pack's manifest, oagfx.yaml. The pack replaces pictures and
// models the game draws. It does not change the simulation, and this reader
// does not build a lookup or draw anything. The words for a path, a pixel
// format, a blend and a game live in names.hpp, which this header includes.

#pragma once

#include "oa/formats/graphics_pack/names.hpp"
#include "oa/formats/oamut/manifest.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::formats::graphics_pack {

/// The manifest format this build reads: the manifest's oagfx value.
inline constexpr int64_t format_version = 1;

/// The name of a pack's manifest.
inline constexpr std::string_view manifest_file = "oagfx.yaml";

/// The most bytes of a pack id.
inline constexpr std::size_t most_id_bytes = oamut::most_id_bytes;

/// The most bytes of a pack's name.
inline constexpr std::size_t most_name_bytes = oamut::most_name_bytes;

/// The most bytes of a pack's description, line feeds included.
inline constexpr std::size_t most_description_bytes = oamut::most_description_bytes;

/// The most bytes of the licence text, line feeds included.
inline constexpr std::size_t most_licence_bytes = most_description_bytes;

/// The most base-game ids one pack may name.
inline constexpr std::size_t most_supported_games = 16;

/// The most tags a pack carries.
inline constexpr std::size_t most_tags = oamut::most_tags;

/// The most assets one pack names.
inline constexpr std::size_t most_assets = 32768;

/// The longest manifest, in bytes. A pack of the most assets, each named in
/// about 250 bytes, fits.
inline constexpr std::size_t most_manifest_bytes = std::size_t{8} * 1024 * 1024;

/// The most values (scalars, mappings and lists) a manifest holds: sixteen
/// for each of the most assets. A tree of this many values peaks near 75 MB
/// while the manifest is read, and is freed before any picture is.
inline constexpr std::size_t most_manifest_values = std::size_t{1} << 19;

/// The most materials one pack names.
inline constexpr std::size_t most_materials = 4096;

/// The most map suns one pack names.
inline constexpr std::size_t most_suns = 4096;

/// The most shader folders one pack lists.
inline constexpr std::size_t most_shaders = 16;

/// The most surfaces one model lists: the most materials its file may hold.
inline constexpr std::size_t most_surfaces = 256;

/// The most pieces one model keeps.
inline constexpr std::size_t most_kept_pieces = 256;

/// The most bytes of a material's name or a kept piece's name.
inline constexpr std::size_t most_part_name_bytes = 256;

/// The lowest priority a pack may declare.
inline constexpr int32_t min_priority = -1000;

/// The highest priority a pack may declare.
inline constexpr int32_t max_priority = 1000;

/// The smallest edge of a texture, in pixels.
inline constexpr int32_t min_edge = 1;

/// The largest edge of a texture, in pixels.
inline constexpr int32_t max_edge = 16384;

/// The most bytes a texture's width, height and format may describe.
inline constexpr std::size_t max_texture_bytes = 256u * 1024u * 1024u;

/// The highest frame index a texture may name.
inline constexpr int32_t max_frame_index = 255;

/// The highest team index a texture may name.
inline constexpr int32_t max_team_index = 9;

/// The most animation frames a material may declare.
inline constexpr int32_t max_animation_frames = 256;

/// The highest first index of a team-colour range.
inline constexpr int32_t max_team_first = 255;

/// The most entries a team-colour range may cover.
inline constexpr int32_t max_team_span = 256;

/// The highest emissive strength a material may declare.
inline constexpr double max_emissive_strength = 16;

/// The highest tiling a material may declare.
inline constexpr double max_tiling = 64;

/// Whether an asset replaces a texture or a model.
enum class AssetRole : uint8_t {
    texture, ///< a picture
    model,   ///< model bytes, stored and not interpreted here
};

/// One file the pack supplies for an original asset.
struct Asset {
    std::string original{};                 ///< the stored name a picture asks for
    std::string file{};                     ///< the package path of the bytes
    AssetRole role{AssetRole::texture};     ///< texture or model
    PixelFormat format{PixelFormat::rgba8}; ///< a texture's pixel format
    int32_t width{0};                       ///< a texture's width, in pixels
    int32_t height{0};                      ///< a texture's height, in pixels
    int32_t frame{-1};                      ///< a texture's frame, or -1 when it matches any
    int32_t team{-1};                       ///< a texture's team, or -1 when it matches any
    /// A model's materials, each with its picture, in the order written; empty
    /// when unwritten, and every part then takes the shipped model's faces.
    std::vector<ModelSurface> surfaces{};
    /// The pieces a model leaves as the player's own model has them, in the
    /// order written; empty when unwritten.
    std::vector<std::string> kept_pieces{};
};

/// How one original surface is drawn when a pack is in effect.
///
/// A map left empty was not written. `team_count` 0 means no team range was
/// written. Scalar factors and `frames` hold their defaults when unwritten.
struct MaterialDecl {
    std::string original{};                    ///< the archive path the material restates
    std::string base{};                        ///< the base map, or empty
    std::string normal{};                      ///< the normal map, or empty
    std::string roughness{};                   ///< the roughness map, or empty
    std::string emissive{};                    ///< the emissive map, or empty
    std::string team_colour{};                 ///< the team-colour map, or empty
    uint8_t base_red{255};                     ///< the base colour's red
    uint8_t base_green{255};                   ///< the base colour's green
    uint8_t base_blue{255};                    ///< the base colour's blue
    uint8_t base_alpha{255};                   ///< the base colour's alpha
    double roughness_factor{1};                ///< multiplies the roughness
    double metallic{0};                        ///< how metallic the surface is
    double emissive_strength{0};               ///< multiplies the emissive map
    double tiling{1};                          ///< how many times the maps repeat
    Blend blend{Blend::opaque};                ///< how the surface combines
    bool two_sided{false};                     ///< true when both sides draw
    PixelFormat format{PixelFormat::rgba8};    ///< the surface's pixel format
    int32_t frames{1};                         ///< how many animation frames the surface has
    int32_t team_first{0};                     ///< the first palette index of the team range
    int32_t team_count{0};                     ///< how many palette indices the team range covers
    MapRole base_role{MapRole::colour};        ///< how the base map is read
    MapRole normal_role{MapRole::data};        ///< how the normal map is read
    MapRole roughness_role{MapRole::data};     ///< how the roughness map is read
    MapRole emissive_role{MapRole::colour};    ///< how the emissive map is read
    MapRole team_colour_role{MapRole::colour}; ///< how the team-colour map is read
};

/// The sun one map is drawn under. A byte is 128 at zero.
struct SunDecl {
    std::string map{}; ///< the played map's name, in stored form
    uint8_t x{128};    ///< the sun's x, 128 at zero
    uint8_t y{128};    ///< the sun's y, 128 at zero
    uint8_t z{128};    ///< the sun's z, 128 at zero
};

/// One whole-picture effect. `strength` 0 leaves the picture unchanged and 1 is the full effect.
struct EffectDecl {
    PictureEffect effect{PictureEffect::vignette}; ///< which effect
    double strength{1};                            ///< 0 to 1
};

/// A graphics pack, as its manifest describes it.
struct Manifest {
    int64_t format{0};                          ///< the oagfx value, 1 when read
    std::string id{};                           ///< the pack id
    std::string name{};                         ///< the pack's name
    oamut::Version version{};                   ///< the pack's version
    oamut::Author author{};                     ///< who wrote the pack
    std::string description{};                  ///< the description; empty when unwritten
    int32_t priority{0};                        ///< which pack wins a shared name
    std::vector<std::string> supported_games{}; ///< base-game ids; omitted means totala
    /// Expansions that must be on. Empty when the manifest names none.
    std::vector<std::string> required_expansions{};
    std::string licence{};                 ///< the licence text the author filled in
    std::string requires_engine{};         ///< the engine requirement, as written
    std::string homepage{};                ///< an address; empty when unwritten
    std::vector<std::string> tags{};       ///< tags, in the order written
    std::vector<Asset> assets{};           ///< the files, in the order written
    std::vector<MaterialDecl> materials{}; ///< the surfaces, in the order written
    std::vector<SunDecl> suns{};           ///< one sun per map, in the order written
    std::vector<EffectDecl> effects{};     ///< whole-picture effects, in the order written
    /// The folders of the pack's shaders, package paths, each holding an
    /// `oashader.yaml`, in the order written; empty when unwritten.
    std::vector<std::string> shaders{};
};

/// One broken rule, where it is written. The same record a mutator uses.
using Problem = oamut::Problem;

/// Reads a manifest.
///
/// Collects every broken rule. A document that is not the strict YAML of a
/// mod profile is one problem. `homepage`, `tags` and `requires.engine`
/// follow the shared package-key rules, and tags are then limited to four.
/// `supportedGames` left out means `totala`. `requiredExpansions` left out
/// means none. `iron-plague` is an expansion, not a base game. `licence` is required.
/// A `file` or `shaders` path that contains a colon is refused. An `original`
/// must already be the stored form from canonical_archive_name. A surface's
/// `texture` starts with the pack's id and a slash, and names an rgba8 texture
/// of the pack that has no frame and no team; that is checked once every asset
/// has been read without a problem. The manifest is left unchanged when any
/// rule is broken. This function does not open files and does not build a
/// lookup.
///
/// @param bytes the manifest's bytes
/// @param[out] manifest the manifest; left unchanged when any rule is broken
/// @param[in,out] problems one entry appended for each broken rule
/// @return true when the manifest was read and `problems` gained nothing
[[nodiscard]] bool
read_manifest(std::span<const uint8_t> bytes, Manifest& manifest, std::vector<Problem>& problems);

/// Describes a problem the way a manifest's diagnostics read.
///
/// @param problem the problem
/// @return `oagfx.yaml:<line>:<column>: <key>: <message>`
[[nodiscard]] std::string describe(const Problem& problem);

} // namespace oa::formats::graphics_pack
