// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a surface is drawn, and which picture or model stands in for an
// original one. A material is a base colour plus any further maps. The
// lookup answers a name with the enhanced asset installed under that name,
// or with the original the caller still holds.
//
// Nothing here draws. With no enhanced asset installed, a resolve returns
// the original and allocates nothing. A caller that has no programmable
// picture asks make_lookup and gets no lookup at all.

#pragma once

#include "oa/formats/graphics_pack/names.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace oa::present::materials {

/// Bytes of one pixel in an rgba8 picture: red, green, blue, alpha.
inline constexpr std::size_t bytes_per_pixel = 4;

/// Longest name the lookup accepts, in bytes. The same limit as an archive path.
inline constexpr std::size_t max_name_bytes = oa::formats::graphics_pack::max_archive_name_bytes;

/// Most enhanced textures and models one lookup holds, together, counting names.
inline constexpr std::size_t max_assets = 65536;

/// Largest enhanced picture the lookup stores, in bytes.
inline constexpr std::size_t max_picture_bytes = 256u * 1024u * 1024u;

/// Largest enhanced model the lookup stores, in bytes.
inline constexpr std::size_t max_model_bytes = 256u * 1024u * 1024u;

/// Most bytes of enhanced assets one lookup stores, pictures and models together.
inline constexpr std::size_t max_installed_bytes = 512u * 1024u * 1024u;

/// A pixel format, shared with a graphics pack manifest.
using PixelFormat = oa::formats::graphics_pack::PixelFormat;

/// How a surface combines with what is already drawn.
using Blend = oa::formats::graphics_pack::Blend;

/// Whether a map is colour or data.
using MapRole = oa::formats::graphics_pack::MapRole;

/// A whole-picture effect a pack may name. The list is fixed.
using PictureEffect = oa::formats::graphics_pack::PictureEffect;

/// How one material of a replacement model is drawn.
using ModelSurface = oa::formats::graphics_pack::ModelSurface;

/// Most whole-picture effects one pack may name.
inline constexpr std::size_t most_picture_effects =
    oa::formats::graphics_pack::most_picture_effects;

/// One sRGB colour. Each channel is 0 to 255. Alpha 255 is opaque.
struct Colour {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{255};
};

/// A picture in memory.
///
/// For rgba8, pixels are packed red, green, blue, alpha, one byte a channel,
/// row by row from top to bottom. `pixels` has `width * height *` the format's
/// bytes per pixel when the picture is one the lookup stored. A caller may
/// pass an original whose bytes do not match that count; the lookup returns
/// those bytes as they are. `format` defaults to rgba8, so a picture built as
/// width, height and pixels stays an rgba8 picture.
struct Picture {
    uint32_t width{};
    uint32_t height{};
    std::span<const uint8_t> pixels{};
    PixelFormat format{PixelFormat::rgba8};
};

/// How a surface is drawn.
///
/// The base colour is always present: it is the colour of a surface that
/// has no texture, and the colour a texture is drawn with. This module does
/// not composite the two. A further map is optional. An empty name means
/// the surface has no such map. A scalar, a blend, a team range, a frame
/// count and a pixel format left at the defaults add nothing.
struct Material {
    Colour base_colour{};
    std::string normal{};
    std::string roughness{};
    std::string emissive{};
    std::string team_colour{};
    std::string base{};
    Blend blend{Blend::opaque};
    /// First palette index of the team-colour range. Meaningful when `team_count` is not 0.
    int32_t team_first{0};
    /// How many palette indices the team range covers. 0 means no range.
    int32_t team_count{0};
    PixelFormat format{PixelFormat::rgba8};
    float roughness_factor{1.F};
    float metallic{0.F};
    float emissive_strength{0.F};
    float tiling{1.F};
    /// How many animation frames the surface has. 1 means it does not animate.
    int32_t frames{1};
    bool two_sided{false};
};

/// Reports whether a material names nothing beyond a base colour.
///
/// A set base map, a blend other than opaque, a team range, a pixel format
/// other than rgba8, a scalar other than its default, a frame count other
/// than 1, or both sides drawn, is not plain.
///
/// @param material the surface description
/// @return true when every optional part is at its default
[[nodiscard]] inline bool plain(const Material& material) noexcept {
    return material.normal.empty() && material.roughness.empty() && material.emissive.empty() &&
           material.team_colour.empty() && material.base.empty() &&
           material.blend == Blend::opaque && material.team_count == 0 &&
           material.format == PixelFormat::rgba8 && material.roughness_factor == 1.F &&
           material.metallic == 0.F && material.emissive_strength == 0.F &&
           material.tiling == 1.F && material.frames == 1 && !material.two_sided;
}

/// A material of one colour and no further map.
///
/// This is the description a surface keeps when no enhanced map is installed.
///
/// @param base the base colour
/// @return the material
[[nodiscard]] inline Material colour_only(Colour base) noexcept {
    Material material;
    material.base_colour = base;
    return material;
}

/// Why an install changed nothing.
enum class Refusal : uint8_t {
    /// The asset was installed, or this value is not a refusal.
    none,
    /// The name is empty.
    empty_name,
    /// The name is longer than max_name_bytes.
    name_too_long,
    /// The name has a NUL, an empty segment, or a `.` or `..` segment.
    bad_name,
    /// The picture has a zero edge, is larger than max_picture_bytes, or its
    /// byte count is not its width times its height times its format's size.
    picture_size,
    /// The model has no bytes, or it is larger than max_model_bytes.
    model_size,
    /// The lookup already holds max_assets enhanced names.
    catalogue_full,
    /// Installing would put more than the lookup's byte cap in memory.
    byte_cap,
};

/// What an install did.
enum class InstallStatus : uint8_t {
    /// The name had no enhanced asset from this pack at this frame and team.
    installed,
    /// An enhanced asset of this pack, frame and team was already installed, and it was replaced.
    replaced,
    /// Nothing was changed.
    refused,
};

/// The outcome of installing one asset.
struct InstallResult {
    InstallStatus status{InstallStatus::refused};
    /// Why `status` is `refused`. `none` when the asset was installed.
    Refusal reason{Refusal::none};
};

/// Which pack an install belongs to, and how it ranks against another pack.
///
/// An empty `pack_id` is the unnamed pack. A higher `priority` wins a name
/// that two packs both hold. Equal priority, the later install wins.
struct AssetSource {
    std::string_view pack_id{};
    int32_t priority{0};
};

/// An enhanced picture that stands in for an original texture.
///
/// `name` and `picture.pixels` must stay valid until `install` returns. The
/// lookup copies them. `frame` and `team` of -1 match any frame and team.
struct TextureAsset {
    /// The original texture's name.
    std::string_view name{};
    Picture picture{};
    /// The frame this picture replaces, or -1 when it matches any frame.
    int32_t frame{-1};
    /// The team this picture replaces, or -1 when it matches any team.
    int32_t team{-1};
};

/// An enhanced model that stands in for an original model.
///
/// Every member must stay valid until `install` returns. The lookup copies
/// them. The bytes are not interpreted here, and `surfaces` and `kept_pieces`
/// are returned with them as they are.
struct ModelAsset {
    /// The original model's name.
    std::string_view name{};
    std::span<const uint8_t> bytes{};
    /// The model's materials, each with the pack's picture; empty for none.
    std::span<const ModelSurface> surfaces{};
    /// The pieces the player's own model keeps; empty for none.
    std::span<const std::string> kept_pieces{};
};

/// The picture a draw should use for one texture name.
struct ResolvedTexture {
    /// True when an enhanced texture is installed under the name.
    bool enhanced{};
    /// The enhanced picture, or the original the caller passed.
    Picture picture{};
};

/// The bytes a draw should use for one model name.
struct ResolvedModel {
    /// True when an enhanced model is installed under the name.
    bool enhanced{};
    /// The enhanced bytes, or the original the caller passed.
    std::span<const uint8_t> bytes{};
    /// The id of the pack the enhanced bytes came from; empty for the original.
    std::string_view pack_id{};
    /// That pack's surfaces for the model; empty when it lists none.
    std::span<const ModelSurface> surfaces{};
    /// The pieces that pack leaves as the player's own model has them.
    std::span<const std::string> kept_pieces{};
};

/// Extra pictures stored for one surface.
///
/// The spans point into the lookup until that surface is replaced or removed,
/// or the lookup is cleared or destroyed. `present` is false when the name
/// has no surface. An empty picture is an absent map. The factors are the
/// bytes a shade reads: 255 leaves a sample as it is, and 0 adds nothing.
struct SurfaceRecord {
    bool present{false};
    Picture normal{};
    Picture roughness{};
    Picture emissive{};
    Picture team_colour{};
    uint8_t roughness_factor{255};
    uint8_t metallic{0};
    uint8_t emissive_strength{0};
    /// The base map. Empty when the surface has none.
    Picture base{};
    /// Multiplies the colour. 255 on a channel leaves that channel as it is.
    Colour base_colour{255, 255, 255, 255};
    /// How many times the maps repeat, in 256ths. 256 repeats once.
    uint16_t tiling_256{256};
    Blend blend{Blend::opaque};
    bool two_sided{false};
    PixelFormat format{PixelFormat::rgba8};
    /// 1 means the surface does not animate. Frame 0 is the one that is drawn.
    int32_t frames{1};
    int32_t team_first{0};
    /// 0 means no team range. The range is read only for a palette picture.
    int32_t team_count{0};
    MapRole base_role{MapRole::colour};
    MapRole normal_role{MapRole::data};
    MapRole roughness_role{MapRole::data};
    MapRole emissive_role{MapRole::colour};
    MapRole team_role{MapRole::colour};
};

/// What the card's atlas key adds for one face.
///
/// `declaration` is set when the bake reads the surface into the face's
/// colour. `team` is set when a palette picture has a team range, so two
/// teams do not share a place. Both stay clear when the surface changes
/// nothing, and the key is then the picture's size and bytes.
struct FacePlaceKey {
    bool declaration{false};
    bool team{false};
};

/// The parts of a stored surface the card bake reads into the face.
///
/// A team range is read only for a palette picture that has no base map.
/// A face whose record changes nothing has both flags clear.
///
/// @param record the surface stored for the texture, or one with `present` false
/// @param picture the texture file's format
/// @return which parts the atlas key holds
[[nodiscard]] FacePlaceKey
face_place_key(const SurfaceRecord& record, PixelFormat picture) noexcept;

/// The pictures and factors `install_declared` stores.
///
/// An empty picture is an absent map. The defaults leave a texel as the
/// picture the caller passed, until a sun lights it.
struct DeclaredSurface {
    Picture normal{};
    Picture roughness{};
    Picture emissive{};
    Picture team_colour{};
    Picture base{};
    uint8_t roughness_factor{255};
    uint8_t metallic{0};
    uint8_t emissive_strength{0};
    Colour base_colour{255, 255, 255, 255};
    uint16_t tiling_256{256};
    Blend blend{Blend::opaque};
    bool two_sided{false};
    PixelFormat format{PixelFormat::rgba8};
    int32_t frames{1};
    int32_t team_first{0};
    int32_t team_count{0};
    MapRole base_role{MapRole::colour};
    MapRole normal_role{MapRole::data};
    MapRole roughness_role{MapRole::data};
    MapRole emissive_role{MapRole::colour};
    MapRole team_role{MapRole::colour};
};

/// The sun stored for one map. A byte is 128 at zero. `present` false is no sun.
struct SunRecord {
    bool present{false};
    uint8_t x{128};
    uint8_t y{128};
    uint8_t z{128};
};

/// One whole-picture effect and how strongly it is applied.
///
/// `strength` 0 leaves the picture unchanged. 255 is the full effect.
struct PictureEffectChoice {
    PictureEffect effect{PictureEffect::vignette};
    uint8_t strength{255};
};

/// The effect list one lookup draws with.
///
/// `present` is false when no pack installed a list. The entries are the
/// winning pack's whole list, in the order that pack named them.
struct PictureEffectList {
    bool present{false};
    uint8_t count{};
    std::array<PictureEffectChoice, most_picture_effects> choices{};
};

/// Finds an enhanced asset for an original one by name.
///
/// Names compare equal when they differ only by ASCII case or by `\` against
/// `/`. The extension stays, and a repeated slash is not collapsed. A texture
/// name and a model name do not stand in for each other. With no enhanced
/// asset of the name, the result is the original the caller passed, and its
/// bytes are that caller's, not a copy.
///
/// Two packs may hold one name. A higher priority wins. Equal priority, the
/// later install wins. An exact frame or team beats an unframed picture of
/// any priority. An unframed picture still matches a framed query when no
/// exact picture is installed. Removing the winning pack restores the next
/// one. Removing a name drops every pack's copy.
///
/// An enhanced result's bytes point into the lookup. They stay valid until
/// that asset is replaced or removed, or the lookup is cleared or destroyed.
/// The lookup is for the thread that installs and resolves. It has no lock.
/// It does not draw, and it does not write simulation state.
class Lookup {
  public:

    /// Builds an empty lookup that stores at most `installed_byte_cap` bytes.
    ///
    /// The default cap is max_installed_bytes. The maps start empty and are
    /// not reserved, so an empty lookup allocates nothing for them.
    ///
    /// @param installed_byte_cap the most bytes of pictures and models
    explicit Lookup(std::size_t installed_byte_cap = max_installed_bytes) noexcept;

    /// Returns the bytes of pictures and models the lookup still has room for.
    ///
    /// @return the byte cap less what is stored
    [[nodiscard]] std::size_t room() const noexcept { return byte_cap_ - installed_bytes_; }

    /// Keeps the shader generation unique to this lookup.
    Lookup(const Lookup&) = delete;
    Lookup& operator=(const Lookup&) = delete;

    /// Installs one enhanced texture under its name.
    ///
    /// A later install from the same pack at the same frame and team replaces
    /// that picture. A different pack adds another source of the name. A
    /// refusal leaves the lookup unchanged.
    ///
    /// @param asset the original texture's name and the replacement picture
    /// @param source which pack the picture belongs to
    /// @return whether the texture was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult install(const TextureAsset& asset, AssetSource source = {});

    /// Installs one enhanced model under its name, copying the bytes.
    ///
    /// A later install from the same pack replaces those bytes. A refusal
    /// leaves the lookup unchanged.
    ///
    /// @param asset the original model's name and the replacement bytes
    /// @param source which pack the model belongs to
    /// @return whether the model was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult install(const ModelAsset& asset, AssetSource source = {});

    /// Installs one enhanced model by taking the caller's buffer.
    ///
    /// On success the caller's vector is empty and the stored bytes are that
    /// buffer. A refusal leaves the vector as the caller passed it. The model
    /// has no surfaces and keeps no piece.
    ///
    /// @param name the original model's name
    /// @param[in,out] bytes the model; emptied only when the install succeeds
    /// @param source which pack the model belongs to
    /// @return whether the model was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult
    install(std::string_view name, std::vector<uint8_t>& bytes, AssetSource source = {});

    /// Drops every enhanced texture installed under `name`.
    ///
    /// Every pack's copy goes. The next resolve of that name returns the
    /// original picture.
    ///
    /// @param name the original texture's name
    /// @return true when an enhanced texture of that name was installed
    bool remove_texture(std::string_view name);

    /// Drops every enhanced model installed under `name`.
    ///
    /// Every pack's copy goes. The next resolve of that name returns the
    /// original bytes.
    ///
    /// @param name the original model's name
    /// @return true when an enhanced model of that name was installed
    bool remove_model(std::string_view name);

    /// Drops every asset that belongs to `pack_id`.
    ///
    /// A name that another pack still holds stays, and the next resolve
    /// returns that pack's asset. An empty id is the unnamed pack.
    ///
    /// @param pack_id the pack
    /// @return true when that pack had an asset installed
    bool remove_pack(std::string_view pack_id);

    /// Drops every enhanced texture and model.
    ///
    /// The next resolve of any name returns the original.
    void clear() noexcept;

    /// Reports whether an enhanced texture is installed under `name`.
    ///
    /// @param name the original texture's name
    /// @return true when one is installed
    [[nodiscard]] bool has_texture(std::string_view name) const;

    /// Reports whether an enhanced model is installed under `name`.
    ///
    /// @param name the original model's name
    /// @return true when one is installed
    [[nodiscard]] bool has_model(std::string_view name) const;

    /// How many enhanced texture names are installed.
    ///
    /// Extra frames of a name already stored do not add to the count.
    ///
    /// @return the count
    [[nodiscard]] std::size_t texture_count() const noexcept;

    /// How many enhanced model names are installed.
    ///
    /// @return the count
    [[nodiscard]] std::size_t model_count() const noexcept;

    /// Returns a number no other lookup of this run has, which tells a
    /// lookup from another made later at its address.
    ///
    /// @return the number
    [[nodiscard]] uint64_t serial() const noexcept { return serial_; }

    /// What a lookup holds in memory, part by part.
    struct HeldParts {
        std::size_t model_bytes{};    ///< the models' files
        std::size_t picture_bytes{};  ///< the pictures, every frame of each
        std::size_t material_bytes{}; ///< the maps the materials copied
        std::size_t suns{};           ///< how many maps have a sun
        std::size_t effects{};        ///< how many packs list whole-picture effects
        std::size_t shaders{};        ///< how many packs or packages give shaders
    };

    /// Counts what the lookup holds, part by part. A match that draws a
    /// pack's models holds more beside it: a copy of each of their pictures,
    /// a quarter as many bytes again for its palette indices, and ten times
    /// that quarter for a picture in its owner's colour, one for each team
    /// (model_binding::Replacements).
    ///
    /// @return the bytes and counts
    [[nodiscard]] HeldParts held_parts() const noexcept;

    /// Checks whether a live frame can use any replacement in the lookup.
    ///
    /// @return true for a picture, model, whole-picture effect or unit shader
    [[nodiscard]] bool has_replacements() const noexcept {
        return !textures_.empty() || !models_.empty() || !effects_.empty() || !shaders_.empty();
    }

    /// Checks whether the lookup holds the sun of any map, which lights a
    /// card's picture with or without a replacement beside it.
    ///
    /// @return true when a sun is installed
    [[nodiscard]] bool has_suns() const noexcept { return !suns_.empty(); }

    /// The picture to draw for an original texture.
    ///
    /// When an enhanced texture matches `name`, `frame` and `team`, the
    /// result is that picture. An exact frame or team beats an unframed
    /// picture. An unframed picture matches a framed query when nothing
    /// exact is installed. Otherwise the result is `original`, and its
    /// pixels are `original`'s pixels. `frame` and `team` of -1 ask only
    /// for an unframed picture.
    ///
    /// With nothing installed, this returns before it reads `name`, so a
    /// name of any length allocates nothing.
    ///
    /// @param name the original texture's name; an empty name selects `original`
    /// @param original the picture the game already has for this name
    /// @param frame the frame to match, or -1 for an unframed picture
    /// @param team the team to match, or -1 for an unframed picture
    /// @return the enhanced picture, or `original` when none matches
    [[nodiscard]] ResolvedTexture
    texture(std::string_view name, Picture original, int32_t frame = -1, int32_t team = -1) const;

    /// The bytes to draw for an original model.
    ///
    /// When an enhanced model is installed under `name`, the result is those
    /// bytes, with the surfaces and kept pieces the same pack gave. Otherwise the result is `original`. With nothing installed,
    /// this returns before it reads `name`.
    ///
    /// @param name the original model's name; an empty name selects `original`
    /// @param original the model bytes the game already has for this name
    /// @return the enhanced bytes, or `original` when none is installed
    [[nodiscard]] ResolvedModel
    model(std::string_view name, std::span<const uint8_t> original) const;

    /// Installs the extra pictures of one texture.
    ///
    /// The pictures are copied. An empty picture is an absent map. A picture
    /// that is not empty rgba8 of its stated size is refused, and so is a
    /// name the lookup cannot store or a pack id longer than 64 bytes. The
    /// pictures count toward the byte cap and not toward `max_assets`: the
    /// texture name is already a catalogue entry. A later install from the
    /// same pack replaces that surface. A higher priority wins; equal
    /// priority, the later install wins.
    ///
    /// @param name the original texture's name
    /// @param normal the normal map, or an empty picture
    /// @param roughness the roughness map, or an empty picture
    /// @param emissive the emissive map, or an empty picture
    /// @param team_colour the team-colour mask, or an empty picture
    /// @param roughness_factor 255 leaves a roughness sample as it is
    /// @param metallic 0 adds nothing
    /// @param emissive_strength 0 adds nothing; 16 adds the emissive picture once, 255 sixteen times
    /// @param source which pack the surface belongs to
    /// @return whether the surface was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult install_surface(
        std::string_view name,
        const Picture& normal,
        const Picture& roughness,
        const Picture& emissive,
        const Picture& team_colour,
        uint8_t roughness_factor,
        uint8_t metallic,
        uint8_t emissive_strength,
        AssetSource source = {}
    );

    /// Installs one texture's declared surface.
    ///
    /// The pictures are copied. An empty picture is an absent map. A picture
    /// that is not empty rgba8 of its stated size is refused, and so is a
    /// name the lookup cannot store or a pack id longer than 64 bytes. The
    /// pictures, including the base map, count toward the byte cap and not
    /// toward `max_assets`. A later install from the same pack replaces that
    /// surface. A higher priority wins; equal priority, the later install wins.
    /// Fields left at their defaults do not change a texel on their own.
    ///
    /// @param name the original texture's name
    /// @param declared the pictures and the parameters
    /// @param source which pack the surface belongs to
    /// @return whether the surface was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult install_declared(
        std::string_view name, const DeclaredSurface& declared, AssetSource source = {}
    );

    /// Installs one pack's whole-picture effects.
    ///
    /// The list replaces that pack's earlier list. It does not stack on
    /// another pack's list: the winning pack supplies the whole list. An
    /// empty list, more than `most_picture_effects`, or a pack id longer
    /// than 64 bytes is refused. Effects add no picture bytes.
    ///
    /// @param choices the effects, in the order they are applied
    /// @param source which pack the list belongs to
    /// @return whether the list was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult
    install_picture_effects(std::span<const PictureEffectChoice> choices, AssetSource source = {});

    /// Drops one pack's effect list.
    ///
    /// A later install of that pack that names no list calls this, so the
    /// list stored before does not stay. Other packs' lists are left as
    /// they are. Effects add no picture bytes, and removing a list frees none.
    ///
    /// @param pack_id the pack
    /// @return true when a list of that pack was stored
    bool remove_picture_effects(std::string_view pack_id);

    /// Installs the sun of one map.
    ///
    /// A byte is 128 at zero. A sun adds no picture bytes and does not take a
    /// catalogue name. A later install from the same pack replaces that sun.
    /// A higher priority wins; equal priority, the later install wins.
    ///
    /// @param map the played map's name
    /// @param x the sun's x
    /// @param y the sun's y
    /// @param z the sun's z
    /// @param source which pack the sun belongs to
    /// @return whether the sun was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult
    install_sun(std::string_view map, uint8_t x, uint8_t y, uint8_t z, AssetSource source = {});

    /// The extra pictures installed for a texture.
    ///
    /// With no surface installed, this returns before it reads `name`. An
    /// empty name selects no surface.
    ///
    /// @param name the original texture's name
    /// @return the pictures and factors, or a record with `present` false
    [[nodiscard]] SurfaceRecord surface(std::string_view name) const;

    /// The sun installed for a map.
    ///
    /// With no sun installed, this returns before it reads `map`. An empty
    /// name selects no sun.
    ///
    /// @param map the played map's name
    /// @return the sun, or a record with `present` false
    [[nodiscard]] SunRecord sun(std::string_view map) const;

    /// Installs one pack's shaders, read and checked, in the order the pack
    /// lists them.
    ///
    /// The list replaces that pack's earlier list; an empty list drops it.
    /// Every pack's list is kept:
    /// which shader draws a unit is UnitShading's rule. Shaders add no
    /// picture bytes. A pack id longer than 64 bytes is refused.
    ///
    /// @param shaders the pack's shaders, first listed first
    /// @param source which pack they belong to
    /// @return whether the list was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult
    install_shaders(std::vector<shader_packs::Shader> shaders, AssetSource source = {});

    /// Identifies this lookup's current set of shaders across all lookups.
    ///
    /// @return a new nonzero number on construction and each shader change
    [[nodiscard]] uint64_t shader_generation() const noexcept;

    /// Every installed shader with its pack's priority and install order:
    /// a pack installed later has a larger order, and within a pack the
    /// shader listed first has the larger order, so that it comes first
    /// among equals.
    ///
    /// @return the shaders, in install order
    [[nodiscard]] std::vector<shader_packs::InstalledShader> installed_shaders() const;

    /// The whole-picture effects the winning pack installed.
    ///
    /// With no list installed, this returns before it walks the packs.
    /// A higher priority wins the whole list. Equal priority, the later
    /// install wins.
    ///
    /// @return the list, or one with `present` false
    [[nodiscard]] PictureEffectList picture_effects() const noexcept;

  private:

    /// Hashes an archive path the way two paths compare, without allocating.
    struct ArchiveHash {
        using is_transparent = void;

        /// @param name the path
        /// @return the hash
        [[nodiscard]] std::size_t operator()(std::string_view name) const noexcept {
            return oa::formats::graphics_pack::archive_name_hash(name);
        }
    };

    /// Compares two archive paths by folded case and separator, without allocating.
    struct ArchiveEqual {
        using is_transparent = void;

        /// @param left one path
        /// @param right the other
        /// @return true when they name the same file
        [[nodiscard]] bool
        operator()(std::string_view left, std::string_view right) const noexcept {
            return oa::formats::graphics_pack::archive_names_equal(left, right);
        }
    };

    /// One pack's picture for one frame and team of a name.
    struct PictureSource {
        std::string pack_id{};
        int32_t priority{0};
        uint64_t order{0};
        int32_t frame{-1};
        int32_t team{-1};
        uint32_t width{0};
        uint32_t height{0};
        PixelFormat format{PixelFormat::rgba8};
        std::vector<uint8_t> pixels{};
    };

    /// One pack's model bytes for a name.
    struct ModelSource {
        std::string pack_id{};
        int32_t priority{0};
        uint64_t order{0};
        std::vector<uint8_t> bytes{};
        std::vector<ModelSurface> surfaces{};
        std::vector<std::string> kept_pieces{};
    };

    /// One copied picture of a surface. An empty vector is an absent map.
    struct StoredPicture {
        uint32_t width{};
        uint32_t height{};
        std::vector<uint8_t> pixels{};
    };

    /// One pack's extra pictures and factors for a texture.
    struct SurfaceSource {
        std::string pack_id{};
        int32_t priority{};
        uint64_t order{};
        StoredPicture normal{};
        StoredPicture roughness{};
        StoredPicture emissive{};
        StoredPicture team_colour{};
        StoredPicture base{};
        uint8_t roughness_factor{};
        uint8_t metallic{};
        uint8_t emissive_strength{};
        Colour base_colour{255, 255, 255, 255};
        uint16_t tiling_256{256};
        Blend blend{Blend::opaque};
        bool two_sided{false};
        PixelFormat format{PixelFormat::rgba8};
        int32_t frames{1};
        int32_t team_first{0};
        int32_t team_count{0};
        MapRole base_role{MapRole::colour};
        MapRole normal_role{MapRole::data};
        MapRole roughness_role{MapRole::data};
        MapRole emissive_role{MapRole::colour};
        MapRole team_role{MapRole::colour};
    };

    /// One pack's whole-picture effects. The list is that pack's, not a stack.
    struct EffectSource {
        std::string pack_id{};
        int32_t priority{};
        uint64_t order{};
        uint8_t count{};
        std::array<PictureEffectChoice, most_picture_effects> choices{};
    };

    /// One pack's sun for a map.
    struct SunSource {
        std::string pack_id{};
        int32_t priority{};
        uint64_t order{};
        uint8_t x{};
        uint8_t y{};
        uint8_t z{};
    };

    /// Copies a picture into the lookup once the name and the cap allow it.
    ///
    /// @param name the stored name
    /// @param picture the picture
    /// @param frame the frame, or -1
    /// @param team the team, or -1
    /// @param source which pack
    /// @return the outcome
    [[nodiscard]] InstallResult install_picture(
        std::string name, const Picture& picture, int32_t frame, int32_t team, AssetSource source
    );

    /// Stores model bytes once the name and the cap allow it.
    ///
    /// `incoming` is moved only after the install is known to succeed.
    ///
    /// @param name the stored name
    /// @param[in,out] incoming the bytes
    /// @param surfaces the model's surfaces, copied
    /// @param kept_pieces the pieces the player's own model keeps, copied
    /// @param source which pack
    /// @return the outcome
    [[nodiscard]] InstallResult install_model_bytes(
        std::string name,
        std::vector<uint8_t>& incoming,
        std::span<const ModelSurface> surfaces,
        std::span<const std::string> kept_pieces,
        AssetSource source
    );

    /// Reports whether another name would pass the catalogue limit.
    ///
    /// @return true when texture and model names together have reached max_assets
    [[nodiscard]] bool catalogue_full() const noexcept;

    /// Reports whether `adding` bytes fit once `removing` bytes of a replacement are gone.
    ///
    /// @param adding the new asset's bytes
    /// @param removing the replaced asset's bytes, or 0
    /// @return true when the result would pass the cap
    [[nodiscard]] bool bytes_fit(std::size_t adding, std::size_t removing) const noexcept;

    /// Copies one picture, or records an absent map when the picture is empty.
    ///
    /// @param picture the caller's picture
    /// @param[out] stored the copy
    /// @return false when the picture is neither empty nor a fitting rgba8 picture
    [[nodiscard]] static bool store_picture(const Picture& picture, StoredPicture& stored);

    /// The bytes one stored picture holds.
    ///
    /// @param picture the stored picture
    /// @return its byte count
    [[nodiscard]] static std::size_t stored_bytes(const StoredPicture& picture) noexcept;

    /// The picture bytes one surface holds, including its base map.
    ///
    /// @param source the stored surface
    /// @return the byte count
    [[nodiscard]] static std::size_t surface_bytes(const SurfaceSource& source) noexcept;

    /// A span over a stored picture.
    ///
    /// @param picture the stored picture
    /// @return the span
    [[nodiscard]] static Picture picture_of(const StoredPicture& picture);

    std::size_t byte_cap_;
    uint64_t serial_{};
    std::size_t installed_bytes_{0};
    uint64_t next_order_{1};
    std::unordered_map<std::string, std::vector<PictureSource>, ArchiveHash, ArchiveEqual>
        textures_{};
    std::unordered_map<std::string, std::vector<ModelSource>, ArchiveHash, ArchiveEqual> models_{};
    std::unordered_map<std::string, std::vector<SurfaceSource>, ArchiveHash, ArchiveEqual>
        surfaces_{};
    std::unordered_map<std::string, std::vector<SunSource>, ArchiveHash, ArchiveEqual> suns_{};
    std::vector<EffectSource> effects_{};
    uint64_t shader_generation_{};
    /// Each pack's shaders, with their order (installed_shaders).
    std::vector<shader_packs::InstalledShader> shaders_{};
};

/// A lookup when the picture that is drawing can use one, and otherwise nothing.
///
/// `programmable_materials` false returns null and allocates nothing, so a
/// software picture never builds a lookup. True returns an empty lookup.
///
/// @param programmable_materials the picture claims programmable materials
/// @return the lookup, or null
[[nodiscard]] std::unique_ptr<Lookup> make_lookup(bool programmable_materials);

/// The material a surface draws with.
///
/// A map name the lookup has no texture for is dropped, including `base`.
/// The base colour stays, and so does the spelling of a map name that is
/// kept. With no enhanced texture installed, the result names no map.
///
/// @param material the surface description, including map names that may be absent
/// @param lookup the enhanced assets installed now
/// @return `material` with only the maps the lookup can supply
[[nodiscard]] Material material_in_effect(const Material& material, const Lookup& lookup);

} // namespace oa::present::materials
