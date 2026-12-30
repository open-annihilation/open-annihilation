// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The enhanced-asset lookup. A stored name is the archive path's stored form.
// A query is folded as it is hashed and compared, so a resolve does not build
// a string. With nothing installed, a resolve returns before it reads the name.

#include "oa/present/materials.hpp"

#include "oa/formats/graphics_pack.hpp"

#include <algorithm>
#include <atomic>
#include <utility>

namespace oa::present::materials {
namespace {

static_assert(max_name_bytes == oa::formats::graphics_pack::max_archive_name_bytes);

/// Returns the next lookup's number (Lookup::serial), from 1.
uint64_t next_lookup_serial() noexcept {
    static std::atomic<uint64_t> last{0};
    return ++last;
}

/// Gives each shader set a fresh number, even across lookup lifetimes.
/// Zero means the renderer has yet to read a set.
uint64_t next_shader_generation() noexcept {
    static std::atomic<uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

/// Reports whether a picture is one the lookup can store.
///
/// @param picture the candidate
/// @return true when the edges are non-zero and the byte count is the picture
bool picture_fits(const Picture& picture) {
    if (picture.width == 0 || picture.height == 0)
        return false;
    const std::size_t pixel_bytes = oa::formats::graphics_pack::bytes_per_pixel_of(picture.format);
    if (pixel_bytes == 0 || picture.pixels.size() > max_picture_bytes)
        return false;
    const uint64_t width = picture.width;
    const uint64_t height = picture.height;
    if (width > max_picture_bytes / pixel_bytes || height > max_picture_bytes / pixel_bytes)
        return false;
    const uint64_t pixels = width * height;
    if (pixels > max_picture_bytes / pixel_bytes)
        return false;
    return picture.pixels.size() == pixels * pixel_bytes;
}

/// The stored form of a name, or why the name cannot be stored.
struct PreparedName {
    std::string text{};
    Refusal refusal{Refusal::none};
};

/// Folds `name` into the stored form.
///
/// @param name the caller's name
/// @return the stored form, or a refusal and an empty text
PreparedName prepare_name(std::string_view name) {
    PreparedName prepared;
    if (name.empty()) {
        prepared.refusal = Refusal::empty_name;
        return prepared;
    }
    if (name.size() > max_name_bytes) {
        prepared.refusal = Refusal::name_too_long;
        return prepared;
    }
    if (!oa::formats::graphics_pack::canonical_archive_name(name, prepared.text))
        prepared.refusal = Refusal::bad_name;
    return prepared;
}

/// An install that stored the asset.
///
/// @param status installed or replaced
/// @return the outcome, with no refusal
InstallResult accepted(InstallStatus status) {
    return InstallResult{status, Refusal::none};
}

/// An install that changed nothing.
///
/// @param reason why
/// @return the refusal
InstallResult refused(Refusal reason) {
    return InstallResult{InstallStatus::refused, reason};
}

/// How well a source matches a frame and a team.
///
/// -1 does not match. A higher score is more specific: an exact frame outranks
/// an unframed picture, and an exact team outranks an unframed team.
///
/// @param source_frame the source's frame, or -1
/// @param source_team the source's team, or -1
/// @param frame the query frame, or -1
/// @param team the query team, or -1
/// @return the score, or -1 when the source does not match
int match_score(int32_t source_frame, int32_t source_team, int32_t frame, int32_t team) noexcept {
    if (source_frame >= 0 && source_frame != frame)
        return -1;
    if (source_team >= 0 && source_team != team)
        return -1;
    int score = 0;
    if (source_frame == frame)
        score += 2;
    if (source_team == team)
        score += 1;
    return score;
}

/// Drops `map` when it names a texture the lookup does not have.
///
/// @param[in,out] map a map name; cleared when the lookup has no such texture
/// @param lookup the enhanced assets installed now
void keep_installed(std::string& map, const Lookup& lookup) {
    if (!map.empty() && !lookup.has_texture(map))
        map.clear();
}

/// The most bytes of a pack id the lookup copies.
constexpr std::size_t max_pack_id_bytes = 64;

} // namespace

Lookup::Lookup(std::size_t installed_byte_cap) noexcept
    : byte_cap_(installed_byte_cap), serial_(next_lookup_serial()),
      shader_generation_(next_shader_generation()) {
}

bool Lookup::catalogue_full() const noexcept {
    return textures_.size() + models_.size() >= max_assets;
}

bool Lookup::bytes_fit(std::size_t adding, std::size_t removing) const noexcept {
    if (adding > byte_cap_ || removing > installed_bytes_)
        return false;
    const std::size_t without = installed_bytes_ - removing;
    return without <= byte_cap_ - adding;
}

InstallResult Lookup::install_picture(
    std::string name, const Picture& picture, int32_t frame, int32_t team, AssetSource source
) {
    if (source.pack_id.size() > max_pack_id_bytes)
        return refused(Refusal::bad_name);
    const std::size_t adding = picture.pixels.size();
    auto existing = textures_.find(name);
    const bool named = existing != textures_.end();
    PictureSource* replaced = nullptr;
    if (named) {
        for (PictureSource& stored : existing->second) {
            if (stored.pack_id == source.pack_id && stored.frame == frame && stored.team == team) {
                replaced = &stored;
                break;
            }
        }
    }
    if (!named && catalogue_full())
        return refused(Refusal::catalogue_full);
    const std::size_t removing = replaced == nullptr ? 0 : replaced->pixels.size();
    if (!bytes_fit(adding, removing))
        return refused(Refusal::byte_cap);

    std::vector<uint8_t> pixels(picture.pixels.begin(), picture.pixels.end());
    if (replaced != nullptr) {
        installed_bytes_ = installed_bytes_ - removing + adding;
        replaced->priority = source.priority;
        replaced->order = next_order_++;
        replaced->width = picture.width;
        replaced->height = picture.height;
        replaced->format = picture.format;
        replaced->pixels = std::move(pixels);
        return accepted(InstallStatus::replaced);
    }

    PictureSource stored;
    stored.pack_id = std::string{source.pack_id};
    stored.priority = source.priority;
    stored.order = next_order_++;
    stored.frame = frame;
    stored.team = team;
    stored.width = picture.width;
    stored.height = picture.height;
    stored.format = picture.format;
    stored.pixels = std::move(pixels);
    installed_bytes_ += adding;
    if (!named)
        existing = textures_.try_emplace(std::move(name)).first;
    existing->second.push_back(std::move(stored));
    return accepted(InstallStatus::installed);
}

InstallResult Lookup::install_model_bytes(
    std::string name,
    std::vector<uint8_t>& incoming,
    std::span<const ModelSurface> surfaces,
    std::span<const std::string> kept_pieces,
    AssetSource source
) {
    if (source.pack_id.size() > max_pack_id_bytes)
        return refused(Refusal::bad_name);
    const std::size_t adding = incoming.size();
    auto existing = models_.find(name);
    const bool named = existing != models_.end();
    ModelSource* replaced = nullptr;
    if (named) {
        for (ModelSource& stored : existing->second) {
            if (stored.pack_id == source.pack_id) {
                replaced = &stored;
                break;
            }
        }
    }
    if (!named && catalogue_full())
        return refused(Refusal::catalogue_full);
    const std::size_t removing = replaced == nullptr ? 0 : replaced->bytes.size();
    if (!bytes_fit(adding, removing))
        return refused(Refusal::byte_cap);

    installed_bytes_ = installed_bytes_ - removing + adding;
    if (replaced != nullptr) {
        replaced->priority = source.priority;
        replaced->order = next_order_++;
        replaced->bytes = std::move(incoming);
        replaced->surfaces.assign(surfaces.begin(), surfaces.end());
        replaced->kept_pieces.assign(kept_pieces.begin(), kept_pieces.end());
        return accepted(InstallStatus::replaced);
    }

    ModelSource stored;
    stored.pack_id = std::string{source.pack_id};
    stored.priority = source.priority;
    stored.order = next_order_++;
    stored.bytes = std::move(incoming);
    stored.surfaces.assign(surfaces.begin(), surfaces.end());
    stored.kept_pieces.assign(kept_pieces.begin(), kept_pieces.end());
    if (!named)
        existing = models_.try_emplace(std::move(name)).first;
    existing->second.push_back(std::move(stored));
    return accepted(InstallStatus::installed);
}

InstallResult Lookup::install(const TextureAsset& asset, AssetSource source) {
    PreparedName prepared = prepare_name(asset.name);
    if (prepared.refusal != Refusal::none)
        return refused(prepared.refusal);
    if (!picture_fits(asset.picture))
        return refused(Refusal::picture_size);
    return install_picture(
        std::move(prepared.text), asset.picture, asset.frame, asset.team, source
    );
}

InstallResult Lookup::install(const ModelAsset& asset, AssetSource source) {
    PreparedName prepared = prepare_name(asset.name);
    if (prepared.refusal != Refusal::none)
        return refused(prepared.refusal);
    if (asset.bytes.empty() || asset.bytes.size() > max_model_bytes)
        return refused(Refusal::model_size);
    std::vector<uint8_t> copied(asset.bytes.begin(), asset.bytes.end());
    return install_model_bytes(
        std::move(prepared.text), copied, asset.surfaces, asset.kept_pieces, source
    );
}

InstallResult
Lookup::install(std::string_view name, std::vector<uint8_t>& bytes, AssetSource source) {
    PreparedName prepared = prepare_name(name);
    if (prepared.refusal != Refusal::none)
        return refused(prepared.refusal);
    if (bytes.empty() || bytes.size() > max_model_bytes)
        return refused(Refusal::model_size);
    return install_model_bytes(std::move(prepared.text), bytes, {}, {}, source);
}

bool Lookup::remove_texture(std::string_view name) {
    if (textures_.empty())
        return false;
    const auto found = textures_.find(name);
    if (found == textures_.end())
        return false;
    for (const PictureSource& source : found->second)
        installed_bytes_ -= source.pixels.size();
    textures_.erase(found);
    return true;
}

bool Lookup::remove_model(std::string_view name) {
    if (models_.empty())
        return false;
    const auto found = models_.find(name);
    if (found == models_.end())
        return false;
    for (const ModelSource& source : found->second)
        installed_bytes_ -= source.bytes.size();
    models_.erase(found);
    return true;
}

bool Lookup::remove_pack(std::string_view pack_id) {
    bool removed = false;
    for (auto texture = textures_.begin(); texture != textures_.end();) {
        std::vector<PictureSource>& sources = texture->second;
        std::size_t index = 0;
        while (index < sources.size()) {
            if (sources[index].pack_id == pack_id) {
                installed_bytes_ -= sources[index].pixels.size();
                sources.erase(sources.begin() + static_cast<std::ptrdiff_t>(index));
                removed = true;
            } else {
                ++index;
            }
        }
        if (sources.empty())
            texture = textures_.erase(texture);
        else
            ++texture;
    }
    for (auto model = models_.begin(); model != models_.end();) {
        std::vector<ModelSource>& sources = model->second;
        std::size_t index = 0;
        while (index < sources.size()) {
            if (sources[index].pack_id == pack_id) {
                installed_bytes_ -= sources[index].bytes.size();
                sources.erase(sources.begin() + static_cast<std::ptrdiff_t>(index));
                removed = true;
            } else {
                ++index;
            }
        }
        if (sources.empty())
            model = models_.erase(model);
        else
            ++model;
    }
    for (auto surface = surfaces_.begin(); surface != surfaces_.end();) {
        std::vector<SurfaceSource>& sources = surface->second;
        std::size_t index = 0;
        while (index < sources.size()) {
            if (sources[index].pack_id == pack_id) {
                installed_bytes_ -= surface_bytes(sources[index]);
                sources.erase(sources.begin() + static_cast<std::ptrdiff_t>(index));
                removed = true;
            } else {
                ++index;
            }
        }
        if (sources.empty())
            surface = surfaces_.erase(surface);
        else
            ++surface;
    }
    for (auto sun = suns_.begin(); sun != suns_.end();) {
        std::vector<SunSource>& sources = sun->second;
        std::size_t index = 0;
        while (index < sources.size()) {
            if (sources[index].pack_id == pack_id) {
                sources.erase(sources.begin() + static_cast<std::ptrdiff_t>(index));
                removed = true;
            } else {
                ++index;
            }
        }
        if (sources.empty())
            sun = suns_.erase(sun);
        else
            ++sun;
    }
    if (remove_picture_effects(pack_id))
        removed = true;
    const auto first_shader = std::remove_if(
        shaders_.begin(), shaders_.end(), [&](const shader_packs::InstalledShader& shader) {
            return shader.pack_id == pack_id;
        }
    );
    if (first_shader != shaders_.end()) {
        shaders_.erase(first_shader, shaders_.end());
        shader_generation_ = next_shader_generation();
        removed = true;
    }
    return removed;
}

InstallResult
Lookup::install_shaders(std::vector<shader_packs::Shader> shaders, AssetSource source) {
    if (source.pack_id.size() > max_pack_id_bytes)
        return refused(Refusal::bad_name);
    const auto first_shader = std::remove_if(
        shaders_.begin(), shaders_.end(), [&](const shader_packs::InstalledShader& shader) {
            return shader.pack_id == source.pack_id;
        }
    );
    const bool replaced = first_shader != shaders_.end();
    shaders_.erase(first_shader, shaders_.end());
    if (replaced || !shaders.empty())
        shader_generation_ = next_shader_generation();
    // A pack's place among packs, then its list's order within the pack,
    // first listed highest.
    const uint64_t pack_order = next_order_++;
    for (std::size_t index = 0; index < shaders.size(); ++index) {
        shader_packs::InstalledShader installed;
        installed.pack_id = std::string{source.pack_id};
        installed.priority = source.priority;
        installed.order = static_cast<uint32_t>(
            pack_order * formats::graphics_pack::most_shaders + (shaders.size() - index)
        );
        installed.shader = std::move(shaders[index]);
        shaders_.push_back(std::move(installed));
    }
    return accepted(replaced ? InstallStatus::replaced : InstallStatus::installed);
}

uint64_t Lookup::shader_generation() const noexcept {
    return shader_generation_;
}

std::vector<shader_packs::InstalledShader> Lookup::installed_shaders() const {
    return shaders_;
}

bool Lookup::remove_picture_effects(std::string_view pack_id) {
    bool removed = false;
    std::size_t effect = 0;
    while (effect < effects_.size()) {
        if (effects_[effect].pack_id == pack_id) {
            effects_.erase(effects_.begin() + static_cast<std::ptrdiff_t>(effect));
            removed = true;
        } else {
            ++effect;
        }
    }
    return removed;
}

void Lookup::clear() noexcept {
    textures_.clear();
    models_.clear();
    surfaces_.clear();
    suns_.clear();
    effects_.clear();
    if (!shaders_.empty()) {
        shaders_.clear();
        shader_generation_ = next_shader_generation();
    }
    installed_bytes_ = 0;
}

bool Lookup::has_texture(std::string_view name) const {
    if (textures_.empty())
        return false;
    return textures_.find(name) != textures_.end();
}

bool Lookup::has_model(std::string_view name) const {
    if (models_.empty())
        return false;
    return models_.find(name) != models_.end();
}

std::size_t Lookup::texture_count() const noexcept {
    return textures_.size();
}

std::size_t Lookup::model_count() const noexcept {
    return models_.size();
}

Lookup::HeldParts Lookup::held_parts() const noexcept {
    HeldParts held;
    for (const auto& [name, sources] : models_)
        for (const ModelSource& source : sources)
            held.model_bytes += source.bytes.size();
    for (const auto& [name, sources] : textures_)
        for (const PictureSource& source : sources)
            held.picture_bytes += source.pixels.size();
    for (const auto& [name, sources] : surfaces_)
        for (const SurfaceSource& source : sources)
            held.material_bytes += surface_bytes(source);
    held.suns = suns_.size();
    held.effects = effects_.size();
    held.shaders = shaders_.size();
    return held;
}

ResolvedTexture
Lookup::texture(std::string_view name, Picture original, int32_t frame, int32_t team) const {
    ResolvedTexture resolved;
    resolved.picture = original;
    if (textures_.empty())
        return resolved;
    const auto found = textures_.find(name);
    if (found == textures_.end())
        return resolved;

    const PictureSource* winner = nullptr;
    int winner_score = -1;
    for (const PictureSource& source : found->second) {
        const int score = match_score(source.frame, source.team, frame, team);
        if (score < 0)
            continue;
        const bool better =
            winner == nullptr || score > winner_score ||
            (score == winner_score &&
             (source.priority > winner->priority ||
              (source.priority == winner->priority && source.order > winner->order)));
        if (better) {
            winner = &source;
            winner_score = score;
        }
    }
    if (winner == nullptr)
        return resolved;
    resolved.enhanced = true;
    resolved.picture.width = winner->width;
    resolved.picture.height = winner->height;
    resolved.picture.format = winner->format;
    resolved.picture.pixels = std::span<const uint8_t>(winner->pixels);
    return resolved;
}

ResolvedModel Lookup::model(std::string_view name, std::span<const uint8_t> original) const {
    ResolvedModel resolved;
    resolved.bytes = original;
    if (models_.empty())
        return resolved;
    const auto found = models_.find(name);
    if (found == models_.end())
        return resolved;

    const ModelSource* winner = nullptr;
    for (const ModelSource& source : found->second) {
        const bool better = winner == nullptr || source.priority > winner->priority ||
                            (source.priority == winner->priority && source.order > winner->order);
        if (better)
            winner = &source;
    }
    if (winner == nullptr)
        return resolved;
    resolved.enhanced = true;
    resolved.bytes = std::span<const uint8_t>(winner->bytes);
    resolved.pack_id = winner->pack_id;
    resolved.surfaces = winner->surfaces;
    resolved.kept_pieces = winner->kept_pieces;
    return resolved;
}

bool Lookup::store_picture(const Picture& picture, StoredPicture& stored) {
    stored = {};
    if (picture.width == 0 && picture.height == 0 && picture.pixels.empty())
        return true;
    if (picture.format != PixelFormat::rgba8 || !picture_fits(picture))
        return false;
    stored.width = picture.width;
    stored.height = picture.height;
    stored.pixels.assign(picture.pixels.begin(), picture.pixels.end());
    return true;
}

std::size_t Lookup::stored_bytes(const StoredPicture& picture) noexcept {
    return picture.pixels.size();
}

std::size_t Lookup::surface_bytes(const SurfaceSource& source) noexcept {
    return stored_bytes(source.normal) + stored_bytes(source.roughness) +
           stored_bytes(source.emissive) + stored_bytes(source.team_colour) +
           stored_bytes(source.base);
}

Picture Lookup::picture_of(const StoredPicture& picture) {
    Picture out;
    out.width = picture.width;
    out.height = picture.height;
    out.pixels = std::span<const uint8_t>(picture.pixels);
    return out;
}

InstallResult Lookup::install_surface(
    std::string_view name,
    const Picture& normal,
    const Picture& roughness,
    const Picture& emissive,
    const Picture& team_colour,
    uint8_t roughness_factor,
    uint8_t metallic,
    uint8_t emissive_strength,
    AssetSource source
) {
    DeclaredSurface declared;
    declared.normal = normal;
    declared.roughness = roughness;
    declared.emissive = emissive;
    declared.team_colour = team_colour;
    declared.roughness_factor = roughness_factor;
    declared.metallic = metallic;
    declared.emissive_strength = emissive_strength;
    return install_declared(name, declared, source);
}

InstallResult Lookup::install_declared(
    std::string_view name, const DeclaredSurface& declared, AssetSource source
) {
    if (source.pack_id.size() > max_pack_id_bytes)
        return refused(Refusal::bad_name);
    PreparedName prepared = prepare_name(name);
    if (prepared.refusal != Refusal::none)
        return refused(prepared.refusal);

    SurfaceSource incoming;
    incoming.pack_id = std::string{source.pack_id};
    incoming.priority = source.priority;
    incoming.roughness_factor = declared.roughness_factor;
    incoming.metallic = declared.metallic;
    incoming.emissive_strength = declared.emissive_strength;
    incoming.base_colour = declared.base_colour;
    incoming.tiling_256 = declared.tiling_256;
    incoming.blend = declared.blend;
    incoming.two_sided = declared.two_sided;
    incoming.format = declared.format;
    incoming.frames = declared.frames;
    incoming.team_first = declared.team_first;
    incoming.team_count = declared.team_count;
    incoming.base_role = declared.base_role;
    incoming.normal_role = declared.normal_role;
    incoming.roughness_role = declared.roughness_role;
    incoming.emissive_role = declared.emissive_role;
    incoming.team_role = declared.team_role;
    if (!store_picture(declared.normal, incoming.normal) ||
        !store_picture(declared.roughness, incoming.roughness) ||
        !store_picture(declared.emissive, incoming.emissive) ||
        !store_picture(declared.team_colour, incoming.team_colour) ||
        !store_picture(declared.base, incoming.base))
        return refused(Refusal::picture_size);

    // Each stored picture is already within max_picture_bytes, so the counts fit.
    const std::size_t adding = surface_bytes(incoming);

    auto existing = surfaces_.find(prepared.text);
    const bool named = existing != surfaces_.end();
    SurfaceSource* replaced = nullptr;
    if (named) {
        for (SurfaceSource& stored : existing->second) {
            if (stored.pack_id == source.pack_id) {
                replaced = &stored;
                break;
            }
        }
    }
    std::size_t removing = 0;
    if (replaced != nullptr)
        removing = surface_bytes(*replaced);
    if (!bytes_fit(adding, removing))
        return refused(Refusal::byte_cap);

    incoming.order = next_order_++;
    installed_bytes_ = installed_bytes_ - removing + adding;
    if (replaced != nullptr) {
        *replaced = std::move(incoming);
        return accepted(InstallStatus::replaced);
    }
    if (!named)
        existing = surfaces_.try_emplace(std::move(prepared.text)).first;
    existing->second.push_back(std::move(incoming));
    return accepted(InstallStatus::installed);
}

InstallResult
Lookup::install_picture_effects(std::span<const PictureEffectChoice> choices, AssetSource source) {
    if (source.pack_id.size() > max_pack_id_bytes)
        return refused(Refusal::bad_name);
    if (choices.empty() || choices.size() > most_picture_effects)
        return refused(Refusal::bad_name);

    EffectSource* replaced = nullptr;
    for (EffectSource& stored : effects_) {
        if (stored.pack_id == source.pack_id) {
            replaced = &stored;
            break;
        }
    }
    if (replaced != nullptr) {
        replaced->priority = source.priority;
        replaced->order = next_order_++;
        replaced->count = static_cast<uint8_t>(choices.size());
        replaced->choices = {};
        for (std::size_t index = 0; index != choices.size(); ++index)
            replaced->choices[index] = choices[index];
        return accepted(InstallStatus::replaced);
    }

    EffectSource stored;
    stored.pack_id = std::string{source.pack_id};
    stored.priority = source.priority;
    stored.order = next_order_++;
    stored.count = static_cast<uint8_t>(choices.size());
    for (std::size_t index = 0; index != choices.size(); ++index)
        stored.choices[index] = choices[index];
    effects_.push_back(std::move(stored));
    return accepted(InstallStatus::installed);
}

InstallResult
Lookup::install_sun(std::string_view map, uint8_t x, uint8_t y, uint8_t z, AssetSource source) {
    if (source.pack_id.size() > max_pack_id_bytes)
        return refused(Refusal::bad_name);
    PreparedName prepared = prepare_name(map);
    if (prepared.refusal != Refusal::none)
        return refused(prepared.refusal);

    auto existing = suns_.find(prepared.text);
    const bool named = existing != suns_.end();
    SunSource* replaced = nullptr;
    if (named) {
        for (SunSource& stored : existing->second) {
            if (stored.pack_id == source.pack_id) {
                replaced = &stored;
                break;
            }
        }
    }
    if (replaced != nullptr) {
        replaced->priority = source.priority;
        replaced->order = next_order_++;
        replaced->x = x;
        replaced->y = y;
        replaced->z = z;
        return accepted(InstallStatus::replaced);
    }

    SunSource stored;
    stored.pack_id = std::string{source.pack_id};
    stored.priority = source.priority;
    stored.order = next_order_++;
    stored.x = x;
    stored.y = y;
    stored.z = z;
    if (!named)
        existing = suns_.try_emplace(std::move(prepared.text)).first;
    existing->second.push_back(std::move(stored));
    return accepted(InstallStatus::installed);
}

SurfaceRecord Lookup::surface(std::string_view name) const {
    SurfaceRecord record;
    if (surfaces_.empty() || name.empty())
        return record;
    const auto found = surfaces_.find(name);
    if (found == surfaces_.end())
        return record;
    const SurfaceSource* winner = nullptr;
    for (const SurfaceSource& source : found->second) {
        const bool better = winner == nullptr || source.priority > winner->priority ||
                            (source.priority == winner->priority && source.order > winner->order);
        if (better)
            winner = &source;
    }
    if (winner == nullptr)
        return record;
    record.present = true;
    record.normal = picture_of(winner->normal);
    record.roughness = picture_of(winner->roughness);
    record.emissive = picture_of(winner->emissive);
    record.team_colour = picture_of(winner->team_colour);
    record.roughness_factor = winner->roughness_factor;
    record.metallic = winner->metallic;
    record.emissive_strength = winner->emissive_strength;
    record.base = picture_of(winner->base);
    record.base_colour = winner->base_colour;
    record.tiling_256 = winner->tiling_256;
    record.blend = winner->blend;
    record.two_sided = winner->two_sided;
    record.format = winner->format;
    record.frames = winner->frames;
    record.team_first = winner->team_first;
    record.team_count = winner->team_count;
    record.base_role = winner->base_role;
    record.normal_role = winner->normal_role;
    record.roughness_role = winner->roughness_role;
    record.emissive_role = winner->emissive_role;
    record.team_role = winner->team_role;
    return record;
}

PictureEffectList Lookup::picture_effects() const noexcept {
    PictureEffectList list;
    if (effects_.empty())
        return list;
    const EffectSource* winner = nullptr;
    for (const EffectSource& source : effects_) {
        const bool better = winner == nullptr || source.priority > winner->priority ||
                            (source.priority == winner->priority && source.order > winner->order);
        if (better)
            winner = &source;
    }
    if (winner == nullptr)
        return list;
    // An installed list has at least one effect. An empty list is refused.
    list.present = true;
    list.count = winner->count;
    list.choices = winner->choices;
    return list;
}

SunRecord Lookup::sun(std::string_view map) const {
    SunRecord record;
    const auto found = suns_.find(map);
    if (found == suns_.end())
        return record;
    const SunSource* winner = nullptr;
    for (const SunSource& source : found->second) {
        const bool better = winner == nullptr || source.priority > winner->priority ||
                            (source.priority == winner->priority && source.order > winner->order);
        if (better)
            winner = &source;
    }
    if (winner == nullptr)
        return record;
    record.present = true;
    record.x = winner->x;
    record.y = winner->y;
    record.z = winner->z;
    return record;
}

std::unique_ptr<Lookup> make_lookup(bool programmable_materials) {
    if (!programmable_materials)
        return {};
    return std::make_unique<Lookup>();
}

Material material_in_effect(const Material& material, const Lookup& lookup) {
    Material resolved = material;
    keep_installed(resolved.base, lookup);
    keep_installed(resolved.normal, lookup);
    keep_installed(resolved.roughness, lookup);
    keep_installed(resolved.emissive, lookup);
    keep_installed(resolved.team_colour, lookup);
    return resolved;
}

} // namespace oa::present::materials
