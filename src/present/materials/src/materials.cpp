// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The enhanced-asset lookup. Names are stored folded to lower-case ASCII.
// The bytes of an installed asset are copied, so the caller's buffer can
// change after install returns. A resolve with nothing installed returns
// the caller's own bytes.

#include "oa/present/materials.hpp"

namespace oa::present::materials {
namespace {

/// Folds ASCII letters in `name` to lower case. Other bytes stay as they are.
///
/// @param name a name no longer than max_name_bytes
/// @return the folded name
std::string fold_name(std::string_view name) {
    std::string folded(name.size(), '\0');
    for (std::size_t index = 0; index < name.size(); ++index) {
        const unsigned char byte = static_cast<unsigned char>(name[index]);
        if (byte >= 'A' && byte <= 'Z')
            folded[index] = static_cast<char>(byte - 'A' + 'a');
        else
            folded[index] = static_cast<char>(byte);
    }
    return folded;
}

/// The key `name` is stored under, or empty when `name` cannot be installed.
///
/// @param name the caller's name
/// @return the folded name, or empty when `name` is empty or too long
std::string lookup_key(std::string_view name) {
    if (name.empty() || name.size() > max_name_bytes)
        return {};
    return fold_name(name);
}

/// Reports whether a picture is one the lookup can store.
///
/// @param picture the candidate
/// @return true when the edges are non-zero and the byte count is the picture
bool picture_fits(const Picture& picture) {
    if (picture.width == 0 || picture.height == 0)
        return false;
    if (picture.pixels.size() > max_picture_bytes)
        return false;
    const uint64_t width = picture.width;
    const uint64_t height = picture.height;
    if (width > max_picture_bytes / bytes_per_pixel || height > max_picture_bytes / bytes_per_pixel)
        return false;
    const uint64_t pixels = width * height;
    if (pixels > max_picture_bytes / bytes_per_pixel)
        return false;
    return picture.pixels.size() == pixels * bytes_per_pixel;
}

/// Reports whether the lookup cannot take another asset.
///
/// @param textures how many enhanced textures are installed
/// @param models how many enhanced models are installed
/// @return true when the two counts together have reached max_assets
bool catalogue_full(std::size_t textures, std::size_t models) {
    return textures + models >= max_assets;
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

/// Drops `map` when it names a texture the lookup does not have.
///
/// @param[in,out] map a map name; cleared when the lookup has no such texture
/// @param lookup the enhanced assets installed now
void keep_installed(std::string& map, const Lookup& lookup) {
    if (!map.empty() && !lookup.has_texture(map))
        map.clear();
}

} // namespace

InstallResult Lookup::install(const TextureAsset& asset) {
    if (asset.name.empty())
        return refused(Refusal::empty_name);
    if (asset.name.size() > max_name_bytes)
        return refused(Refusal::name_too_long);
    if (!picture_fits(asset.picture))
        return refused(Refusal::picture_size);
    const std::string key = fold_name(asset.name);
    const auto existing = textures_.find(key);
    const bool replacing = existing != textures_.end();
    if (!replacing && catalogue_full(textures_.size(), models_.size()))
        return refused(Refusal::catalogue_full);

    StoredPicture stored;
    stored.width = asset.picture.width;
    stored.height = asset.picture.height;
    stored.pixels.assign(asset.picture.pixels.begin(), asset.picture.pixels.end());
    if (replacing)
        existing->second = std::move(stored);
    else
        textures_.emplace(key, std::move(stored));
    return accepted(replacing ? InstallStatus::replaced : InstallStatus::installed);
}

InstallResult Lookup::install(const ModelAsset& asset) {
    if (asset.name.empty())
        return refused(Refusal::empty_name);
    if (asset.name.size() > max_name_bytes)
        return refused(Refusal::name_too_long);
    if (asset.bytes.empty() || asset.bytes.size() > max_model_bytes)
        return refused(Refusal::model_size);
    const std::string key = fold_name(asset.name);
    const auto existing = models_.find(key);
    const bool replacing = existing != models_.end();
    if (!replacing && catalogue_full(textures_.size(), models_.size()))
        return refused(Refusal::catalogue_full);

    std::vector<uint8_t> bytes(asset.bytes.begin(), asset.bytes.end());
    if (replacing)
        existing->second = std::move(bytes);
    else
        models_.emplace(key, std::move(bytes));
    return accepted(replacing ? InstallStatus::replaced : InstallStatus::installed);
}

bool Lookup::remove_texture(std::string_view name) {
    const std::string key = lookup_key(name);
    if (key.empty())
        return false;
    return textures_.erase(key) != 0;
}

bool Lookup::remove_model(std::string_view name) {
    const std::string key = lookup_key(name);
    if (key.empty())
        return false;
    return models_.erase(key) != 0;
}

void Lookup::clear() noexcept {
    textures_.clear();
    models_.clear();
}

bool Lookup::has_texture(std::string_view name) const {
    const std::string key = lookup_key(name);
    if (key.empty())
        return false;
    return textures_.find(key) != textures_.end();
}

bool Lookup::has_model(std::string_view name) const {
    const std::string key = lookup_key(name);
    if (key.empty())
        return false;
    return models_.find(key) != models_.end();
}

std::size_t Lookup::texture_count() const noexcept {
    return textures_.size();
}

std::size_t Lookup::model_count() const noexcept {
    return models_.size();
}

ResolvedTexture Lookup::texture(std::string_view name, Picture original) const {
    ResolvedTexture resolved;
    resolved.picture = original;
    const std::string key = lookup_key(name);
    if (key.empty())
        return resolved;
    const auto found = textures_.find(key);
    if (found == textures_.end())
        return resolved;
    resolved.enhanced = true;
    resolved.picture.width = found->second.width;
    resolved.picture.height = found->second.height;
    resolved.picture.pixels = std::span<const uint8_t>(found->second.pixels);
    return resolved;
}

ResolvedModel Lookup::model(std::string_view name, std::span<const uint8_t> original) const {
    ResolvedModel resolved;
    resolved.bytes = original;
    const std::string key = lookup_key(name);
    if (key.empty())
        return resolved;
    const auto found = models_.find(key);
    if (found == models_.end())
        return resolved;
    resolved.enhanced = true;
    resolved.bytes = std::span<const uint8_t>(found->second);
    return resolved;
}

Material material_in_effect(const Material& material, const Lookup& lookup) {
    Material resolved = material;
    keep_installed(resolved.normal, lookup);
    keep_installed(resolved.roughness, lookup);
    keep_installed(resolved.emissive, lookup);
    keep_installed(resolved.team_colour, lookup);
    return resolved;
}

} // namespace oa::present::materials
