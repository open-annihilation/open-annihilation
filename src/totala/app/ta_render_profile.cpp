// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "ta_render_profile.hpp"

#include "oa/present/display.hpp"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/surface.hpp"

#include <algorithm>

namespace oa::app {
namespace {

/// Gives the match's tables, the same for every picture and colour set.
oa::present::ColourTables match_colours(void* context, oa::present::PictureUse, uint8_t) {
    const auto& tables = *static_cast<const TaRenderTables*>(context);
    oa::present::ColourTables colours;
    colours.palette = tables.palette;
    colours.shade = tables.shade;
    colours.light = tables.light;
    if (tables.gray_palette)
        colours.gray = tables.gray;
    return colours;
}

/// Gives a team's ramp, the same for every colour set.
std::span<const uint8_t> match_team_ramp(void* context, uint8_t, uint8_t team) {
    const auto& tables = *static_cast<const TaRenderTables*>(context);
    return team < tables.team_ramps.size() ? std::span<const uint8_t>(tables.team_ramps[team])
                                           : std::span<const uint8_t>{};
}

} // namespace

std::array<uint8_t, 256> gray_table(const oa::PaletteBytes& palette) noexcept {
    std::array<uint8_t, 256> table{};
    oa::present::DisplayContext display;
    display.flags = oa::present::display_flag_gray_table;
    display.gray_table = table.data();
    oa::present::build_gray_table(display, oa::present::palette_from_bytes(palette));
    return table;
}

void TaRenderTables::set_palette(const oa::PaletteBytes& bytes) {
    palette = bytes;
    if (gray_palette == bytes)
        return;
    gray = gray_table(bytes);
    gray_palette = bytes;
}

oa::present::ModelPolicy default_model_policy() noexcept {
    namespace model = oa::present::model;
    return {
        {model::default_light_x, model::default_light_y, model::default_light_z},
        model::default_light_scale,
        oa::present::ModelShading::corner_wrapped,
        0
    };
}

TaRenderProfile::TaRenderProfile() noexcept {
    profile.context = &tables;
    profile.colours = &match_colours;
    profile.team_ramp = &match_team_ramp;
    profile.model = default_model_policy();
    profile.minimap = &minimap_source;
    profile.terrain = &terrain_source;
    profile.turned_blends_half = true;
}

oa::PaletteBytes palette_bytes(const oa::present::ColourTables& colours) noexcept {
    oa::PaletteBytes bytes{};
    if (colours.palette.size() >= bytes.size())
        std::copy_n(colours.palette.begin(), bytes.size(), bytes.begin());
    return bytes;
}

} // namespace oa::app
