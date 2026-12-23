// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/render_profile.hpp"

#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/present/model_pipeline.hpp"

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

KingdomsRenderProfile::KingdomsRenderProfile() noexcept {
    rules.context = this;
    rules.colours = [](void* context, PictureUse use, uint8_t colour_set) {
        return static_cast<KingdomsRenderProfile*>(context)->colours(use, colour_set);
    };
    rules.team_sequence = team_sequence;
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

} // namespace oa::kingdoms::present::scene
