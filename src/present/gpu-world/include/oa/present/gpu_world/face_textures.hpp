// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A model's faces sampled from a truecolour picture in place of a palette
// frame. The picture may be any size the materials lookup stores. A team
// texture keeps the frame numbered by the owner's team colour. The classic
// model image does not read a replacement.

#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/present/gpu_world/texel.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/renderer.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::gpu_world {

/// One texel of a face: red, green, blue and alpha, 0 to 255.
struct FaceTexel {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
};

/// The picture a face samples.
///
/// A truecolour picture is packed red, green, blue, alpha, row by row from
/// the top, `width * height * texel_bytes` bytes, at its own size. A palette8
/// replacement is one index a texel in `pixels`, and the card bake reads those
/// indices through the game palette. Any other palette picture is the frame
/// the texture shows. A picture with a zero edge, or a palette frame the
/// samplers cannot read, samples transparent.
struct FacePicture {
    /// True when `pixels` is packed rgba. False for a palette frame or for
    /// palette indices.
    bool truecolour{};
    /// How `pixels` are stored. rgba8 is packed colour. palette8 is one index
    /// a texel. A palette frame leaves this at rgba8 and `pixels` empty.
    materials::PixelFormat format{materials::PixelFormat::rgba8};
    uint32_t width{};
    uint32_t height{};
    /// Truecolour texels, or palette indices. Empty for a palette frame.
    std::span<const uint8_t> pixels{};
    /// The palette frame. Null for a truecolour picture and for palette indices.
    const scene::FacePicture* palette_frame{};
};

/// Reports whether the picture that is drawing takes a replacement texture.
///
/// True only when that picture claims programmable materials. The classic
/// picture does not, and a caller leaves the lookup unread in that case.
///
/// @param capabilities the claims of the picture that is drawing
/// @return true when a replacement may stand in for a palette frame
[[nodiscard]] bool replacements_apply(const renderer::Capabilities& capabilities) noexcept;

/// Reports whether the picture that is drawing draws a unit from the model
/// an installed graphics pack gives in place of the game's own.
///
/// True when that picture claims replacement models. Every renderer may:
/// one that leaves the battlefield to the processor draws the pack's model
/// there, with the pack's pictures and the owner's colour, and reads nothing
/// else of a pack.
///
/// @param capabilities the claims of the picture that is drawing
/// @return true when a pack's model may stand in for the game's own
[[nodiscard]] bool models_apply(const renderer::Capabilities& capabilities) noexcept;

/// The lookup a picture may fill, or null when that picture cannot use one.
///
/// A picture that does not claim programmable materials gets null, and no
/// lookup is built. A picture that does gets an empty lookup.
///
/// @param capabilities the claims of the picture that is drawing
/// @return the lookup, or null
[[nodiscard]] std::unique_ptr<materials::Lookup>
enhanced_lookup(const renderer::Capabilities& capabilities);

/// Returns the lookup bind_drawing_replacements stored: the installed pictures
/// and models, effects and unit shaders the frame reads, or null.
///
/// @return the lookup, or null
[[nodiscard]] const materials::Lookup* bound_drawing_replacements() noexcept;

/// Returns the lookup a unit's replacement model is found in
/// (model_binding::Replacements::find): the one bind_drawing_replacements
/// stored for a picture with programmable materials, or the one
/// bind_model_replacements stored for a picture that reads a pack's models
/// alone. Null where no pack gives a model.
///
/// @return the lookup, or null
[[nodiscard]] const materials::Lookup* bound_model_replacements() noexcept;

/// Binds the installed packs' models for a picture that leaves the
/// battlefield to the processor, and nothing else of a pack: the lookup
/// bind_drawing_replacements stores, the sun and the card's lookup are all
/// cleared.
///
/// A null lookup, or one that holds no model, stores null. The pointer is
/// not copied. It stays valid while the picture draws.
///
/// @param lookup the installed models (materials::PackParts::models), or null
void bind_model_replacements(const materials::Lookup* lookup) noexcept;

/// Binds the lookup the picture that is drawing reads, and the sun of the map
/// being played.
///
/// The live picture's claim is read from the engine session. A null lookup,
/// one with no replacements, or a live picture without programmable
/// materials stores null, and the models are then found in what was stored
/// (bound_model_replacements). The sun is read independently of the replacements.
/// An empty `played_map`, or a map with no sun in the lookup, leaves the sun
/// off. The pointer is not copied. It stays valid while the picture draws.
///
/// @param lookup the installed pictures, or null
/// @param played_map the map being played; empty leaves the sun off
void bind_drawing_replacements(
    const materials::Lookup* lookup, std::string_view played_map = {}
) noexcept;

/// The truecolour picture a card face samples, or a palette picture.
///
/// The result is a palette picture, with no lookup asked, when no lookup is
/// bound, when `name` is empty, or when `team` is set. A team face keeps the
/// palette frame numbered by the owner's colour. Otherwise the bound lookup
/// is asked for `name` at `animated_frame`. An exact frame wins. An unframed
/// picture stands in when no exact frame is installed. An rgba8 picture is
/// truecolour. A palette8 picture keeps its indices. The bytes stay the
/// lookup's, at the picture's own size.
///
/// @param name the texture's name, as the model stores it
/// @param team true when the face is coloured by the owner's team
/// @param animated_frame the running frame of an animated texture; 0 for a
///        fixed texture and for an animated texture's first frame
/// @return the picture to pack; not truecolour when the palette frame shows
[[nodiscard]] FacePicture
card_face_picture(std::string_view name, bool team, uint16_t animated_frame);

/// Reads installed graphics packs and shader packages into one lookup.
///
/// `graphics` is the player's Graphics folder, not a pack folder. Each
/// subdirectory that holds `oagfx.yaml` is a pack. `carried` are the pack
/// folders the mod being played carries, in the order its profile names
/// them. They are installed first and the Graphics folder's packs after
/// them, in name order, so a higher priority wins a shared name and, at
/// equal priority, a pack of the player's Graphics folder wins over the
/// mod's, and a pack the mod names later over one it names earlier. A
/// carried folder is read as a Graphics folder's pack is, shader included;
/// one with no readable manifest is passed over with a line in `notes`
/// naming the folder. A picture that neither claims programmable materials
/// nor draws on a card returns null, and no folder is opened, unless it
/// claims replacement models: it then reads only the packs' models and the
/// pictures their surfaces name (materials::PackParts::models), and a lookup
/// that holds no model returns null. A picture that draws the battlefield on
/// the card reads every part, the map's sun among them. Only a picture
/// with programmable materials reads `shaders`. A pack whose
/// manifest cannot be read is passed over, and so is a picture or model of
/// a pack that cannot be read or stored, each with a line in `notes` naming
/// the pack, the part and why (materials::installed_packs lists the packs and
/// materials::lookup_from_packs reads them). A pack of the Graphics folder
/// whose id `off` names is taken off the list before the lookup is made: it
/// is not read and adds no note, so a pack of lower priority that replaces
/// the same name shows. A carried pack is never taken off. A lookup that
/// holds no picture, model, whole-picture effect, unit shader or map's sun
/// returns null.
///
/// @param graphics the player's Graphics folder
/// @param playing_id the base game being played
/// @param[out] notes where each pack or part passed over is noted; null keeps none
/// @param carried the pack folders the mod being played carries
/// @param shaders the player's Shaders folder, or empty to omit standalone shaders
/// @param off the ids of the Graphics folder's packs the player turned off
/// @return the lookup, or null
[[nodiscard]] std::unique_ptr<materials::Lookup> load_installed_replacements(
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::vector<std::string>* notes = nullptr,
    std::span<const std::filesystem::path> carried = {},
    const std::filesystem::path& shaders = {},
    std::span<const std::string> off = {}
);

/// Reads installed graphics packs and shader packages into one lookup, as
/// the overload above does, for a picture whose claims the caller names
/// instead of the engine session's live picture.
///
/// @param claims what the picture that will draw claims
/// @param graphics the player's Graphics folder
/// @param playing_id the base game being played
/// @param[out] notes where each pack or part passed over is noted; null keeps none
/// @param carried the pack folders the mod being played carries
/// @param shaders the player's Shaders folder, or empty to omit standalone shaders
/// @param off the ids of the Graphics folder's packs the player turned off
/// @param installed_byte_cap the most bytes of pictures and models the lookup stores
/// @return the lookup, or null
[[nodiscard]] std::unique_ptr<materials::Lookup> load_installed_replacements(
    const renderer::Capabilities& claims,
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::vector<std::string>* notes,
    std::span<const std::filesystem::path> carried,
    const std::filesystem::path& shaders,
    std::span<const std::string> off,
    std::size_t installed_byte_cap = materials::max_installed_bytes
);

/// The picture a face samples.
///
/// When `replacements` is false, or `lookup` is null, or the lookup has no
/// picture for the texture's name, the result is the palette frame: the
/// first frame, `animated_frame` for an animated texture, or frame `team`
/// for a team texture. A team texture always keeps that frame, so the
/// owner's colour still shows when another face takes a replacement, and
/// when a picture is installed under the team texture's own name.
///
/// When `replacements` is true and the lookup holds a picture for a texture
/// that is not a team texture, the result is that picture at its own size.
/// A picture installed for `animated_frame` wins. An unframed picture still
/// stands in for every frame when no exact frame is installed. Its bytes
/// stay the lookup's. A team texture does not consult the lookup.
///
/// @param texture the mesh's texture
/// @param team the owner's team colour, 0 to 9, selecting a team texture's frame
/// @param animated_frame the running frame of an animated texture
/// @param replacements the picture that is drawing claims programmable materials
/// @param lookup the installed pictures; null reads the palette frame
/// @return the picture to sample
[[nodiscard]] FacePicture face_picture(
    const MeshTexture& texture,
    uint8_t team,
    uint16_t animated_frame,
    bool replacements,
    const materials::Lookup* lookup
);

/// Samples one texel of a face picture.
///
/// `u` and `v` are 0 to 1, as a mesh corner stores them, and a value outside
/// that range is clamped to the edge. The texel is at floor(u * (width - 1))
/// and floor(v * (height - 1)), for any positive size. A truecolour texel is
/// the picture's own bytes. A palette texel is the palette entry with
/// `gamma` applied, opaque; a texel past the classic sampler's 64 KiB window
/// is palette index 0.
///
/// @param picture the picture face_picture returned
/// @param u horizontal coordinate, 0 to 1
/// @param v vertical coordinate, 0 to 1
/// @param palette game palette
/// @param gamma display gamma; 1 leaves a palette entry unchanged
/// @return the texel; transparent when the picture cannot be sampled
[[nodiscard]] FaceTexel sample_face(
    const FacePicture& picture, float u, float v, const Palette& palette, float gamma
) noexcept;

/// Converts a normalized coordinate to a texel within an edge.
///
/// @param coordinate position from zero to one
/// @param edge number of texels
/// @return the clamped column or row
[[nodiscard]] int32_t coordinate_to_texel(float coordinate, uint32_t edge) noexcept;

/// Reads a texel, clamping its position to the picture.
///
/// @param picture the replacement picture
/// @param x column
/// @param y row
/// @return the colour and alpha
[[nodiscard]] FaceTexel truecolour_texel(const FacePicture& picture, int64_t x, int64_t y) noexcept;

/// Samples a palette frame within the classic sampler's window.
///
/// @param frame the indexed picture
/// @param u_fixed column in 16.16
/// @param v_fixed row in 16.16
/// @param palette colours for the indices
/// @param gamma display gamma
/// @return the texel, or palette entry zero outside the frame or window
[[nodiscard]] FaceTexel palette_sample(
    const scene::FacePicture& frame,
    int64_t u_fixed,
    int64_t v_fixed,
    const Palette& palette,
    float gamma
) noexcept;

} // namespace oa::present::gpu_world
