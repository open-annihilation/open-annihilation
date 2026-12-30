// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Faces sampled from a truecolour replacement or from the palette frame the
// classic model image would show.
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/base/game_math/wrap.hpp"

#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/gpu_world/texel.hpp"
#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/surface/palette.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <limits>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::present::gpu_world {
namespace {

/// Texels the classic sampler reads from the start of a palette frame.
constexpr uint32_t palette_sampler_window = 0x10000;
constexpr uint8_t opaque = 255;

/// The lookup bound for the picture that is drawing. Null leaves every face
/// on its palette frame and asks nothing.
const materials::Lookup* bound_replacements = nullptr;
// The lookup a unit's replacement model is found in: bound_replacements, or
// the models a picture drawn by the processor reads.
const materials::Lookup* bound_models = nullptr;

using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_mul;

/// The palette entry at `index`, with gamma, opaque.
FaceTexel palette_texel(const Palette& palette, uint8_t index, float gamma) noexcept {
    const PaletteEntry& entry = palette.entries[index];
    return {
        gamma_channel(entry.r, gamma),
        gamma_channel(entry.g, gamma),
        gamma_channel(entry.b, gamma),
        opaque
    };
}

/// Reports whether a lookup picture has the bytes its size names.
bool picture_bytes(const materials::Picture& picture) noexcept {
    if (picture.width == 0 || picture.height == 0)
        return false;
    if (picture.width > (std::numeric_limits<uint64_t>::max() / texel_bytes) / picture.height)
        return false;
    const uint64_t need = static_cast<uint64_t>(picture.width) * picture.height * texel_bytes;
    return picture.pixels.size() == need;
}

/// The palette frame a texture shows, or null when that frame cannot be read.
const scene::FacePicture*
palette_frame_of(const MeshTexture& texture, uint8_t team, uint16_t animated_frame) {
    std::size_t index = 0;
    if (texture.kind == TextureKind::team)
        index = team;
    else if (texture.kind == TextureKind::animated)
        index = animated_frame;
    if (index >= texture.frames.size())
        return nullptr;
    const scene::FacePicture& frame = texture.frames[index];
    if (frame.indices == nullptr || frame.width == 0 || frame.height == 0)
        return nullptr;
    return &frame;
}

/// A face picture of one palette frame.
FacePicture from_palette(const scene::FacePicture* frame) {
    FacePicture picture;
    if (frame == nullptr)
        return picture;
    picture.palette_frame = frame;
    picture.width = static_cast<uint32_t>(frame->width);
    picture.height = static_cast<uint32_t>(frame->height);
    return picture;
}

} // namespace

/// The texel column or row of a 0-to-1 coordinate on an edge of `edge` texels.
int32_t coordinate_to_texel(float coordinate, uint32_t edge) noexcept {
    if (edge <= 1)
        return 0;
    double clamped = coordinate;
    if (!(clamped > 0.0))
        clamped = 0.0;
    if (clamped > 1.0)
        clamped = 1.0;
    const double scaled = clamped * static_cast<double>(edge - 1);
    if (scaled >= static_cast<double>(INT32_MAX))
        return INT32_MAX;
    return static_cast<int32_t>(std::floor(scaled));
}

/// A truecolour texel, clamped to the picture.
FaceTexel truecolour_texel(const FacePicture& picture, int64_t x, int64_t y) noexcept {
    if (picture.width == 0 || picture.height == 0 || picture.pixels.empty())
        return {};
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x >= picture.width)
        x = static_cast<int64_t>(picture.width) - 1;
    if (y >= picture.height)
        y = static_cast<int64_t>(picture.height) - 1;
    const uint64_t offset =
        (static_cast<uint64_t>(y) * picture.width + static_cast<uint64_t>(x)) * texel_bytes;
    if (offset + texel_bytes > picture.pixels.size())
        return {};
    const uint8_t* texel = picture.pixels.data() + offset;
    return {texel[0], texel[1], texel[2], texel[3]};
}

/// A palette texel through the classic sampler's window.
///
/// A coordinate past the window, or past the frame, is palette index 0.
FaceTexel palette_sample(
    const scene::FacePicture& frame,
    int64_t u_fixed,
    int64_t v_fixed,
    const Palette& palette,
    float gamma
) noexcept {
    const int32_t u = static_cast<int32_t>(u_fixed);
    const int32_t v = static_cast<int32_t>(v_fixed);
    if (u_fixed != u || v_fixed != v || frame.indices == nullptr)
        return palette_texel(palette, 0, gamma);
    const int32_t offset = wrap_add(u >> 16, wrap_mul(v >> 16, frame.width));
    uint8_t index = 0;
    const auto count = static_cast<uint32_t>(frame.width) * static_cast<uint32_t>(frame.height);
    if (offset >= 0 && static_cast<uint32_t>(offset) < palette_sampler_window &&
        static_cast<uint32_t>(offset) < count)
        index = frame.indices[offset];
    return palette_texel(palette, index, gamma);
}

bool replacements_apply(const renderer::Capabilities& capabilities) noexcept {
    return capabilities.programmable_materials;
}

bool models_apply(const renderer::Capabilities& capabilities) noexcept {
    return capabilities.replacement_models;
}

std::unique_ptr<materials::Lookup> enhanced_lookup(const renderer::Capabilities& capabilities) {
    return materials::make_lookup(replacements_apply(capabilities));
}

void bind_drawing_replacements(
    const materials::Lookup* lookup, std::string_view played_map
) noexcept {
    const materials::Lookup* bound = lookup;
    if (bound && (!bound->has_replacements() ||
                  !replacements_apply(renderer::engine_session().claims(renderer::Path::live))))
        bound = nullptr;
    bound_replacements = bound;
    bound_models = bound;
    materials::bind_draw_light(materials::map_light(lookup, played_map));
    materials::bind_card_lookup(bound);
}

const materials::Lookup* bound_model_replacements() noexcept {
    return bound_models;
}

void bind_model_replacements(const materials::Lookup* lookup) noexcept {
    // A picture drawn by the processor takes no face picture, sun or shader
    // of a pack, whatever a card's picture bound before it. A pack that gives
    // only a sun binds no lookup, so the sun is cleared on its own account.
    bound_replacements = nullptr;
    materials::bind_draw_light(materials::map_light(nullptr, {}));
    materials::bind_card_lookup(nullptr);
    bound_models = lookup != nullptr && lookup->model_count() != 0 ? lookup : nullptr;
}

const materials::Lookup* bound_drawing_replacements() noexcept {
    return bound_replacements;
}

FacePicture card_face_picture(std::string_view name, bool team, uint16_t animated_frame) {
    const materials::Lookup* lookup = bound_replacements;
    if (lookup == nullptr)
        return {};
    if (team)
        return {};
    if (name.empty())
        return {};
    const materials::ResolvedTexture resolved =
        lookup->texture(name, {}, static_cast<int32_t>(animated_frame));
    if (!resolved.enhanced)
        return {};
    if (resolved.picture.width == 0)
        return {};
    if (resolved.picture.height == 0)
        return {};
    FacePicture picture;
    picture.format = resolved.picture.format;
    picture.width = resolved.picture.width;
    picture.height = resolved.picture.height;
    picture.pixels = resolved.picture.pixels;
    if (resolved.picture.format == materials::PixelFormat::palette8) {
        const uint64_t need =
            static_cast<uint64_t>(resolved.picture.width) * resolved.picture.height;
        if (resolved.picture.pixels.size() != need)
            return {};
        return picture;
    }
    if (!picture_bytes(resolved.picture))
        return {};
    picture.truecolour = true;
    return picture;
}

std::unique_ptr<materials::Lookup> load_installed_replacements(
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::vector<std::string>* notes,
    std::span<const std::filesystem::path> carried,
    const std::filesystem::path& shaders,
    std::span<const std::string> off
) {
    return load_installed_replacements(
        renderer::engine_session().claims(renderer::Path::live),
        graphics,
        playing_id,
        notes,
        carried,
        shaders,
        off
    );
}

std::unique_ptr<materials::Lookup> load_installed_replacements(
    const renderer::Capabilities& claims,
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::vector<std::string>* notes,
    std::span<const std::filesystem::path> carried,
    const std::filesystem::path& shaders,
    std::span<const std::string> off,
    std::size_t installed_byte_cap
) {
    // A picture with programmable materials reads every part of a pack, and
    // so does one that draws the battlefield on the card, for the map's sun.
    // One that leaves the battlefield to the processor reads the models
    // alone, where it claims them.
    const bool models_only =
        !replacements_apply(claims) && !claims.draws_on_card && models_apply(claims);
    if (!models_only && !sun_shadow_reads_pack(replacements_apply(claims), claims.uses_card))
        return nullptr;
    // The mod's packs go first, so at equal priority the player's own win.
    // A pack the player turned off leaves the list here, before any of its
    // files is read; the mod's own are listed apart, so none of them does.
    std::vector<materials::InstalledPack> packs =
        materials::installed_packs({}, playing_id, carried);
    for (materials::InstalledPack& pack : materials::installed_packs(graphics, playing_id))
        if (std::find(off.begin(), off.end(), pack.id) == off.end())
            packs.push_back(std::move(pack));
    if (models_only) {
        std::unique_ptr<materials::Lookup> models = materials::lookup_from_packs(
            std::move(packs),
            {},
            playing_id,
            notes,
            materials::PackParts::models,
            installed_byte_cap
        );
        if (!models || models->model_count() == 0)
            return nullptr;
        return models;
    }
    std::vector<std::filesystem::path> shader_folders;
    std::copy_if(
        carried.begin(),
        carried.end(),
        std::back_inserter(shader_folders),
        materials::shader_package_folder
    );
    if (replacements_apply(claims)) {
        const auto installed = materials::installed_pack_folders({}, shaders);
        shader_folders.insert(shader_folders.end(), installed.begin(), installed.end());
    }
    if (packs.empty() && shader_folders.empty())
        return nullptr;
    std::unique_ptr<materials::Lookup> lookup = materials::lookup_from_packs(
        std::move(packs),
        shader_folders,
        playing_id,
        notes,
        materials::PackParts::all,
        installed_byte_cap
    );
    if (!lookup || !(lookup->has_replacements() || lookup->has_suns()))
        return nullptr;
    return lookup;
}

FacePicture face_picture(
    const MeshTexture& texture,
    uint8_t team,
    uint16_t animated_frame,
    bool replacements,
    const materials::Lookup* lookup
) {
    if (replacements && lookup != nullptr && texture.kind != TextureKind::team &&
        !texture.name.empty()) {
        const materials::ResolvedTexture resolved =
            lookup->texture(texture.name, {}, static_cast<int32_t>(animated_frame), -1);
        if (resolved.enhanced && picture_bytes(resolved.picture)) {
            FacePicture picture;
            picture.truecolour = true;
            picture.width = resolved.picture.width;
            picture.height = resolved.picture.height;
            picture.pixels = resolved.picture.pixels;
            return picture;
        }
    }
    return from_palette(palette_frame_of(texture, team, animated_frame));
}

FaceTexel sample_face(
    const FacePicture& picture, float u, float v, const Palette& palette, float gamma
) noexcept {
    if (picture.width == 0 || picture.height == 0)
        return {};
    const int32_t x = coordinate_to_texel(u, picture.width);
    const int32_t y = coordinate_to_texel(v, picture.height);
    if (picture.truecolour)
        return truecolour_texel(picture, x, y);
    if (picture.palette_frame == nullptr)
        return {};
    return palette_sample(
        *picture.palette_frame,
        static_cast<int64_t>(x) << 16,
        static_cast<int64_t>(y) << 16,
        palette,
        gamma
    );
}

} // namespace oa::present::gpu_world
