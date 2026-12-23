// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's render profile: every picture and colour set gets the match's
// own tables.

#include "ta_render_profile.hpp"

#include "oa/present/surface.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using oa::app::TaRenderProfile;
using oa::present::ColourTables;
using oa::present::PictureUse;

constexpr std::array uses{
    PictureUse::terrain,
    PictureUse::unit,
    PictureUse::feature,
    PictureUse::effect,
    PictureUse::logo,
    PictureUse::cursor,
    PictureUse::panel,
    PictureUse::font,
    PictureUse::display,
};

/// Asks the profile for one picture's colours, as a backend does.
ColourTables colours_of(const TaRenderProfile& game, PictureUse use, uint8_t colour_set) {
    return game.profile.colours(game.profile.context, use, colour_set);
}

void test_one_palette_for_every_picture() {
    oa::PaletteBytes palette{};
    for (std::size_t at = 0; at < palette.size(); ++at)
        palette[at] = static_cast<uint8_t>(at * 7U + at / 256U);
    TaRenderProfile game;
    OA_CHECK(colours_of(game, PictureUse::unit, 0).palette.empty());
    OA_CHECK(oa::app::palette_bytes(colours_of(game, PictureUse::unit, 0)) == oa::PaletteBytes{});
    OA_CHECK(colours_of(game, PictureUse::unit, 0).shade.empty());
    const std::vector<uint8_t> shade(8192, 3);
    OA_CHECK(colours_of(game, PictureUse::effect, 0).light.empty());
    const std::vector<uint8_t> light(8192, 5);
    OA_CHECK(colours_of(game, PictureUse::terrain, 0).gray.empty());
    game.tables.set_palette(palette);
    game.tables.light = light;
    game.tables.shade = shade;
    for (const PictureUse use : uses)
        for (const uint8_t colour_set : {uint8_t{0}, uint8_t{1}, uint8_t{9}}) {
            const ColourTables colours = colours_of(game, use, colour_set);
            OA_CHECK(colours.palette.data() == palette.data());
            OA_CHECK(colours.palette.size() == palette.size());
            OA_CHECK(colours.shade.data() == shade.data() && colours.shade.size() == shade.size());
            OA_CHECK(std::ranges::equal(colours.gray, oa::app::gray_table(palette)));
            OA_CHECK(colours.light.data() == light.data() && colours.light.size() == light.size());
            OA_CHECK(oa::app::palette_bytes(colours) == palette);
        }
}

/// The profile holds the game's minimap source for the radar compositor.
void test_minimap_source() {
    TaRenderProfile game;
    OA_CHECK(game.profile.minimap == &game.minimap_source);
}

/// The light of 3.1c, until the player changes it.
void test_model_light() {
    const TaRenderProfile game;
    OA_CHECK(game.profile.model.light == (std::array<float, 3>{-0.8F, 1.0F, 0.25F}));
    OA_CHECK(game.profile.model.light_scale == 5.0F);
    OA_CHECK(game.profile.model.shading == oa::present::ModelShading::corner_wrapped);
    OA_CHECK(game.profile.model.ambient == 0);
}

/// Holds every entry of a palette's gray table to the search the fog on the
/// processor grays the battlefield by, which works from the brightness.
void check_gray_table(const oa::PaletteBytes& palette) {
    const oa::Palette entries = oa::present::palette_from_bytes(palette);
    std::array<uint8_t, 256> levels{};
    oa::present::world_renderer::build_gray_levels(entries, levels);
    const auto table = oa::app::gray_table(palette);
    oa::PaletteBytes grayed{};
    ColourTables colours;
    colours.palette = palette;
    colours.gray = table;
    oa::present::write_gray_palette(colours, grayed);
    for (std::size_t index = 0; index < table.size(); ++index) {
        const auto& entry = entries.entries[index];
        const uint8_t expected = levels[(uint32_t{entry.r} + entry.g + entry.b) / 3U];
        OA_CHECK(table[index] == expected);
        OA_CHECK(
            std::equal(
                grayed.begin() + static_cast<std::ptrdiff_t>(index * 4),
                grayed.begin() + static_cast<std::ptrdiff_t>(index * 4 + 4),
                palette.begin() + static_cast<std::ptrdiff_t>(std::size_t{expected} * 4)
            )
        );
    }
    // Without a table nothing is grayed.
    colours.gray = {};
    oa::present::write_gray_palette(colours, grayed);
    OA_CHECK(grayed == palette);
}

void test_gray_table_follows_the_palette() {
    oa::PaletteBytes first{};
    oa::PaletteBytes second{};
    for (std::size_t at = 0; at < first.size(); ++at) {
        first[at] = static_cast<uint8_t>(at * 37U + at / 64U);
        second[at] = static_cast<uint8_t>(at * 11U + 5U);
    }
    check_gray_table(first);
    check_gray_table(second);
    TaRenderProfile game;
    game.tables.set_palette(first);
    const auto before = game.tables.gray;
    game.tables.set_palette(second);
    OA_CHECK(game.tables.gray != before);
    OA_CHECK(game.tables.gray == oa::app::gray_table(second));
}

void test_installed_palette(const oa::AssetStore& assets) {
    const auto file = assets.read("palettes/palette.pal").bytes;
    oa::PaletteBytes palette{};
    OA_CHECK(file.size() == palette.size());
    if (file.size() != palette.size())
        return;
    std::copy(file.begin(), file.end(), palette.begin());
    check_gray_table(palette);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        test_installed_palette(oa::test::require_game_assets("the installed game's palette"));
        return oa::test::check_exit_status();
    }
    test_one_palette_for_every_picture();
    test_gray_table_follows_the_palette();
    test_model_light();
    test_minimap_source();
    return oa::test::check_exit_status();
}
