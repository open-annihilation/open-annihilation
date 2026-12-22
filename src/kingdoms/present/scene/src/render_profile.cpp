// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/render_profile.hpp"

#include "oa/kingdoms/present/output.hpp"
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
    return {
        {light.direction.x, light.direction.y, light.direction.z},
        static_cast<float>(light.diffuse),
        oa::present::ModelShading::face_ambient,
        light.ambient
    };
}

KingdomsRenderProfile::KingdomsRenderProfile() noexcept {
    rules.context = this;
    rules.colours = [](void* context, PictureUse use, uint8_t colour_set) {
        return static_cast<KingdomsRenderProfile*>(context)->colours(use, colour_set);
    };
    rules.team_sequence = team_sequence;
    rules.model = model_policy({});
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
    return tables;
}

} // namespace oa::kingdoms::present::scene
