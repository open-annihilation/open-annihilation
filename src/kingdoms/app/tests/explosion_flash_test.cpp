// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' Explosion flash. Full, the default, mixes white into the ground
// by the shares the drawer already uses for that mix. Reduced mixes less.
// Off draws no flash. A choice stored for Total Annihilation does not change
// Kingdoms' picture.

#include "flat_map.hpp"
#include "renderer_live_scene.hpp"

#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace {

namespace scene = oa::present::scene;
namespace live = oa::app::renderer_live_scene;
namespace settings = oa::ui::engine_settings;
using oa::kingdoms::app::test::FlatMap;

/// What the shared drawer does with one explosion flash.
struct Picture {
    bool built{};
    uint32_t sprites{};
    bool found{};                   ///< the 4 by 4 flash was packed
    std::array<uint8_t, 4> alpha{}; ///< the flash's first row, one column each
};

/// The white mix of the pinned 4 by 4 flash, rows 0, 1 and 31 of 32, and the
/// transparent column. The drawer's own picture of those bytes.
constexpr std::array<uint8_t, 4> white_mix{0, 8, 247, 0};

/// Draws one flash at the strength Kingdoms applies for a chosen level.
///
/// @param chosen the row as Kingdoms has it
/// @return the packed flash, or none when the level draws no flash
Picture draw_flash(settings::ExplosionFlash chosen) {
    FlatMap level(1, 1, 1);
    oa::formats::gaf::RenderedFrame art{};
    art.width = 4;
    art.height = 4;
    art.transparency_index = 255;
    art.coverage.assign(16, 1);
    for (int row = 0; row < 4; ++row)
        art.pixels.insert(art.pixels.end(), {79, 80, 110, 255});
    scene::Frame frame;
    if (chosen != settings::ExplosionFlash::off) {
        scene::SpriteDraw sprite;
        sprite.frame = &art;
        sprite.place = {4, 4};
        frame.sprites.push_back(sprite);
        frame.draws.push_back({scene::DrawKind::lit_sprite, 0});
        frame.flash_strength = chosen == settings::ExplosionFlash::reduced
                                   ? scene::FlashStrength::reduced
                                   : scene::FlashStrength::white;
    }
    oa::PaletteBytes palette{};
    live::Inputs inputs;
    inputs.terrain = &level.source;
    inputs.palette = &palette;
    inputs.frame = &frame;
    inputs.sight.mapping = false;
    inputs.sight.line_of_sight = false;
    inputs.nanolathe_lighting = false;
    inputs.models_on_card = false;
    inputs.left = 0;
    inputs.top = 0;
    inputs.right = scene::terrain_cell_edge;
    inputs.bottom = scene::terrain_cell_edge;
    live::Scene built;
    std::string error;
    Picture result;
    result.built = live::build(inputs, built, error);
    if (!result.built)
        return result;
    result.sprites = built.sprite_count;
    for (const auto& [key, rect] : built.materials) {
        if (rect.width != 4 || rect.height != 4)
            continue;
        result.found = true;
        for (int column = 0; column < 4; ++column) {
            const auto at =
                (static_cast<std::size_t>(rect.y) * built.texture_width + rect.x + column) * 4;
            result.alpha[static_cast<std::size_t>(column)] = built.texture_rgba[at + 3];
        }
    }
    return result;
}

} // namespace

int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(defaults.explosion_flash == settings::ExplosionFlash::full);

    oa::platform::preferences::Values totala;
    totala[std::string{settings::key::explosion_flash}] = "off";
    const auto from_totala = settings::read_settings(totala, kingdoms, false);
    OA_CHECK(from_totala.explosion_flash == settings::ExplosionFlash::full);
    const auto full = draw_flash(from_totala.explosion_flash);
    OA_CHECK(full.built);
    OA_CHECK(full.sprites == 1);
    OA_CHECK(full.found);
    OA_CHECK(full.alpha == white_mix);

    oa::platform::preferences::Values own_off;
    own_off["open-annihilation.kingdoms.explosion-flash"] = "off";
    const auto off_setting = settings::read_settings(own_off, kingdoms, false);
    OA_CHECK(off_setting.explosion_flash == settings::ExplosionFlash::off);
    const auto off = draw_flash(off_setting.explosion_flash);
    OA_CHECK(off.built);
    OA_CHECK(off.sprites == 0);
    OA_CHECK(!off.found);

    oa::platform::preferences::Values own_reduced;
    own_reduced["open-annihilation.kingdoms.explosion-flash"] = "reduced";
    const auto reduced_setting = settings::read_settings(own_reduced, kingdoms, false);
    OA_CHECK(reduced_setting.explosion_flash == settings::ExplosionFlash::reduced);
    const auto reduced = draw_flash(reduced_setting.explosion_flash);
    OA_CHECK(reduced.built);
    OA_CHECK(reduced.sprites == 1);
    OA_CHECK(reduced.found);
    OA_CHECK(reduced.alpha[2] > 0 && reduced.alpha[2] < white_mix[2]);

    OA_CHECK(settings::default_settings({}).explosion_flash == settings::ExplosionFlash::full);
    return oa::test::check_exit_status();
}
