// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/render_profile.hpp"

#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/model_pipeline.hpp"

#include <bitset>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::present::scene {
namespace {

namespace sets = formats::palette_sets;
using oa::present::PictureUse;

/// Tells this game's team pictures from the others: ten frames in a sequence
/// whose name holds logo, in any archive.
bool team_sequence(void*, std::string_view, std::string_view sequence, std::size_t frames) {
    return frames == 10 && oa::present::model_pipeline::fold_texture_name(sequence).find("logo") !=
                               std::string::npos;
}

/// Names a use as the palettes of the game's own drawing do.
palette::Asset asset_of(PictureUse use) noexcept {
    switch (use) {
    case PictureUse::terrain:
        return palette::Asset::map;
    case PictureUse::unit:
        return palette::Asset::unit;
    case PictureUse::feature:
        return palette::Asset::feature;
    case PictureUse::effect:
        return palette::Asset::effect;
    case PictureUse::logo:
        return palette::Asset::logo;
    case PictureUse::cursor:
        return palette::Asset::cursor;
    case PictureUse::panel:
        return palette::Asset::gui;
    case PictureUse::font:
        return palette::Asset::font;
    case PictureUse::display:
        break;
    }
    return palette::Asset::display;
}

/// Gives a table the game has as a span, and an empty one for the others.
std::span<const uint8_t> table(const uint8_t* bytes, std::size_t size) noexcept {
    return bytes ? std::span(bytes, size) : std::span<const uint8_t>{};
}

} // namespace

oa::present::ModelPolicy model_policy(const ModelLight& light) noexcept {
    oa::present::ModelPolicy policy{};
    policy.light = {light.direction.x, light.direction.y, light.direction.z};
    policy.light_scale = static_cast<float>(light.diffuse);
    policy.shading = oa::present::ModelShading::face_ambient;
    policy.ambient = light.ambient;
    constexpr uint8_t hole = 9;
    policy.image_key = hole;
    policy.shot_key = uint8_t{0};
    policy.texture_inset = 0;
    policy.sampled_at_corner = true;
    policy.textured_triangles = true;
    policy.faced_by_first_corners = true;
    policy.unlit_texture_tie = oa::present::TextureTie::first;
    return policy;
}

std::array<std::vector<uint8_t>, team_colour_count> team_ramps(
    const oa::present::model_pipeline::TextureIndex& textures,
    std::span<const uint8_t> palette,
    const oa::present::ModelPolicy& policy
) {
    namespace vision = oa::present::colour_vision;
    static_assert(vision::kPlayerCount == team_colour_count);
    constexpr std::size_t indices = 256;
    // An index in this many frames of a texture is not a team's colour.
    constexpr uint8_t shared_frames = 3;
    std::vector<vision::RawSequence> taken;
    for (const auto& texture : textures.sequences) {
        if (!texture.team || texture.sequence == nullptr ||
            texture.sequence->frames.size() != team_colour_count)
            continue;
        const auto& frames = texture.sequence->frames;
        std::array<uint8_t, indices> shown_in{};
        bool readable = true;
        for (const auto& frame : frames) {
            if (!frame.layers.empty() ||
                frame.pixels.size() != std::size_t{frame.width} * frame.height) {
                readable = false;
                break;
            }
            std::bitset<indices> shows;
            for (const uint8_t index : frame.pixels)
                shows.set(index);
            for (std::size_t index = 0; index < indices; ++index)
                shown_in[index] += shows[index];
        }
        bool mixed = !readable;
        for (std::size_t index = 0; index < indices && !mixed; ++index)
            mixed = index != policy.texture_key && index != policy.image_key &&
                    shown_in[index] >= shared_frames;
        if (mixed)
            continue;
        vision::RawSequence& raw = taken.emplace_back();
        for (std::size_t team = 0; team < team_colour_count; ++team)
            raw.frames[team] = {
                frames[team].pixels.data(), frames[team].pixels.size(), policy.texture_key
            };
    }
    const auto shades = vision::team_shades(taken);
    std::array<std::vector<uint8_t>, team_colour_count> ramps;
    for (std::size_t team = 0; team < team_colour_count; ++team)
        ramps[team] = oa::present::model_binding::ordered_team_ramp(shades[team], palette, policy);
    return ramps;
}

KingdomsRenderProfile::KingdomsRenderProfile() noexcept {
    rules.context = this;
    rules.colours = [](void* context, PictureUse use, uint8_t colour_set) {
        return static_cast<KingdomsRenderProfile*>(context)->colours(use, colour_set);
    };
    rules.team_sequence = team_sequence;
    rules.team_ramp = [](void* context, uint8_t colour_set, uint8_t team) {
        return static_cast<KingdomsRenderProfile*>(context)->team_ramp(colour_set, team);
    };
    rules.model = model_policy({});
    rules.fog.explored = oa::present::ExploredLook::darkened;
    // Ground out of sight all round is mixed half and half with black. Beside
    // other ground its corners' own weight counts, a little less.
    constexpr uint8_t half = 0x80;
    constexpr uint8_t explored_corner = 0x78;
    rules.fog.darkness = half;
    rules.fog.corner_darkness = explored_corner;
    constexpr uint8_t channel_steps = 32;
    rules.blend_steps = channel_steps;
    rules.turned_blends_half = true;
    rules.models_open_behind = true;
    rules.widen_sample = widen_sample;
}

oa::present::ColourTables KingdomsRenderProfile::colours(PictureUse use, uint8_t colour_set) {
    auto chosen = sources;
    chosen.side = colour_set < units.size() ? units[colour_set] : nullptr;
    const auto set = palette::tables_for(asset_of(use), chosen);
    oa::present::ColourTables tables{};
    if (!set.colours)
        return tables;
    const auto [entry, fresh] = shown_.try_emplace(set.colours);
    auto& shown = entry->second;
    if (fresh) {
        palette::Ramp ramp;
        palette::pack_ramp({set.colours, palette_bytes}, ramp);
        for (std::size_t i = 0; i < ramp.samples.size(); ++i) {
            const auto colour = output::display_rgb565(ramp.samples[i]);
            shown[i * 4] = static_cast<uint8_t>(colour >> 16);
            shown[i * 4 + 1] = static_cast<uint8_t>(colour >> 8);
            shown[i * 4 + 2] = static_cast<uint8_t>(colour);
        }
    }
    tables.palette = shown;
    tables.shade = table(set.shade, sets::shade_bytes);
    tables.light = table(set.light, sets::light_bytes);
    tables.gray = table(set.gray, sets::gray_bytes);
    tables.blue = table(set.blue, sets::blue_bytes);
    return tables;
}

std::span<const uint8_t> KingdomsRenderProfile::team_ramp(uint8_t colour_set, uint8_t team) {
    if (textures == nullptr || team >= team_colour_count)
        return {};
    auto found = ramps_.find(colour_set);
    if (found == ramps_.end())
        found = ramps_
                    .emplace(
                        colour_set,
                        team_ramps(
                            *textures, colours(PictureUse::unit, colour_set).palette, rules.model
                        )
                    )
                    .first;
    return found->second[team];
}

} // namespace oa::kingdoms::present::scene
