// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a surface is drawn, and which picture or model stands in for an
// original one. A material is a base colour plus any further maps. The
// lookup answers a name with the enhanced asset installed under that name,
// or with the original the caller still holds.
//
// Nothing here draws, and the picture the game presents does not ask this
// module anything. With no enhanced asset installed, that picture stays the
// original.

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace oa::present::materials {

/// Bytes of one pixel in a picture: red, green, blue, alpha.
inline constexpr std::size_t bytes_per_pixel = 4;

/// Longest name the lookup accepts, in bytes.
inline constexpr std::size_t max_name_bytes = 256;

/// Most enhanced textures and models one lookup holds, together.
inline constexpr std::size_t max_assets = 65536;

/// Largest enhanced picture the lookup copies, in bytes.
inline constexpr std::size_t max_picture_bytes = 256u * 1024u * 1024u;

/// Largest enhanced model the lookup copies, in bytes.
inline constexpr std::size_t max_model_bytes = 256u * 1024u * 1024u;

/// One sRGB colour. Each channel is 0 to 255. Alpha 255 is opaque.
struct Colour {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{255};
};

/// A picture in memory.
///
/// Pixels are packed red, green, blue, alpha, one byte a channel, row by
/// row from top to bottom. `pixels` has `width * height * bytes_per_pixel`
/// bytes when the picture is one the lookup stored. A caller may pass an
/// original whose bytes do not match that count; the lookup returns those
/// bytes as they are.
struct Picture {
    uint32_t width{};
    uint32_t height{};
    std::span<const uint8_t> pixels{};
};

/// How a surface is drawn.
///
/// The base colour is always present: it is the colour of a surface that
/// has no texture, and the colour a texture is drawn with. This module does
/// not composite the two. A further map is optional. An empty name means
/// the surface has no such map.
struct Material {
    Colour base_colour{};
    std::string normal{};
    std::string roughness{};
    std::string emissive{};
    std::string team_colour{};
};

/// Reports whether a material names no further map.
///
/// @param material the surface description
/// @return true when every map name is empty
[[nodiscard]] inline bool plain(const Material& material) noexcept {
    return material.normal.empty() && material.roughness.empty() && material.emissive.empty() &&
           material.team_colour.empty();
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
    /// The picture has a zero edge, is larger than max_picture_bytes, or its
    /// byte count is not its width times its height times bytes_per_pixel.
    picture_size,
    /// The model has no bytes, or it is larger than max_model_bytes.
    model_size,
    /// The lookup already holds max_assets enhanced assets.
    catalogue_full,
};

/// What an install did.
enum class InstallStatus : uint8_t {
    /// The name had no enhanced asset.
    installed,
    /// An enhanced asset of this name was already installed, and it was replaced.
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

/// An enhanced picture that stands in for an original texture.
///
/// `name` and `picture.pixels` must stay valid until `install` returns. The
/// lookup copies them.
struct TextureAsset {
    /// The original texture's name.
    std::string_view name{};
    Picture picture{};
};

/// An enhanced model that stands in for an original model.
///
/// `name` and `bytes` must stay valid until `install` returns. The lookup
/// copies them. The bytes are not interpreted here.
struct ModelAsset {
    /// The original model's name.
    std::string_view name{};
    std::span<const uint8_t> bytes{};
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
};

/// Finds an enhanced asset for an original one by name.
///
/// Names compare equal when they differ only by ASCII case. A texture name
/// and a model name do not stand in for each other. With no enhanced asset
/// of the name, the result is the original the caller passed, and its bytes
/// are that caller's, not a copy.
///
/// An enhanced result's bytes point into the lookup. They stay valid until
/// that asset is replaced or removed, or the lookup is cleared or destroyed.
/// The lookup is for the thread that installs and resolves. It has no lock.
/// It does not draw, and it does not write simulation state.
class Lookup {
  public:

    /// Installs one enhanced texture under its name.
    ///
    /// A later install of the same name, apart from ASCII case, replaces the
    /// earlier picture. A refusal leaves the lookup unchanged.
    ///
    /// @param asset the original texture's name and the replacement picture
    /// @return whether the texture was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult install(const TextureAsset& asset);

    /// Installs one enhanced model under its name.
    ///
    /// A later install of the same name, apart from ASCII case, replaces the
    /// earlier bytes. A refusal leaves the lookup unchanged.
    ///
    /// @param asset the original model's name and the replacement bytes
    /// @return whether the model was installed, replaced an earlier one, or refused
    [[nodiscard]] InstallResult install(const ModelAsset& asset);

    /// Drops the enhanced texture installed under `name`.
    ///
    /// The next resolve of that name returns the original picture.
    ///
    /// @param name the original texture's name, apart from ASCII case
    /// @return true when an enhanced texture of that name was installed
    bool remove_texture(std::string_view name);

    /// Drops the enhanced model installed under `name`.
    ///
    /// The next resolve of that name returns the original bytes.
    ///
    /// @param name the original model's name, apart from ASCII case
    /// @return true when an enhanced model of that name was installed
    bool remove_model(std::string_view name);

    /// Drops every enhanced texture and model.
    ///
    /// The next resolve of any name returns the original.
    void clear() noexcept;

    /// Reports whether an enhanced texture is installed under `name`.
    ///
    /// @param name the original texture's name, apart from ASCII case
    /// @return true when one is installed
    [[nodiscard]] bool has_texture(std::string_view name) const;

    /// Reports whether an enhanced model is installed under `name`.
    ///
    /// @param name the original model's name, apart from ASCII case
    /// @return true when one is installed
    [[nodiscard]] bool has_model(std::string_view name) const;

    /// How many enhanced textures are installed.
    ///
    /// @return the count
    [[nodiscard]] std::size_t texture_count() const noexcept;

    /// How many enhanced models are installed.
    ///
    /// @return the count
    [[nodiscard]] std::size_t model_count() const noexcept;

    /// The picture to draw for an original texture.
    ///
    /// When an enhanced texture is installed under `name`, the result is
    /// that picture. Otherwise the result is `original`, and its pixels are
    /// `original`'s pixels.
    ///
    /// @param name the original texture's name; an empty name selects `original`
    /// @param original the picture the game already has for this name
    /// @return the enhanced picture, or `original` when none is installed
    [[nodiscard]] ResolvedTexture texture(std::string_view name, Picture original) const;

    /// The bytes to draw for an original model.
    ///
    /// When an enhanced model is installed under `name`, the result is those
    /// bytes. Otherwise the result is `original`.
    ///
    /// @param name the original model's name; an empty name selects `original`
    /// @param original the model bytes the game already has for this name
    /// @return the enhanced bytes, or `original` when none is installed
    [[nodiscard]] ResolvedModel
    model(std::string_view name, std::span<const uint8_t> original) const;

  private:

    /// One enhanced picture the lookup owns.
    struct StoredPicture {
        uint32_t width{};
        uint32_t height{};
        std::vector<uint8_t> pixels{};
    };

    std::unordered_map<std::string, StoredPicture> textures_{};
    std::unordered_map<std::string, std::vector<uint8_t>> models_{};
};

/// The material a surface draws with.
///
/// A map name the lookup has no texture for is dropped. The base colour
/// stays, and so does the spelling of a map name that is kept. With no
/// enhanced texture installed, the result names no map.
///
/// @param material the surface description, including map names that may be absent
/// @param lookup the enhanced assets installed now
/// @return `material` with only the maps the lookup can supply
[[nodiscard]] Material material_in_effect(const Material& material, const Lookup& lookup);

} // namespace oa::present::materials
