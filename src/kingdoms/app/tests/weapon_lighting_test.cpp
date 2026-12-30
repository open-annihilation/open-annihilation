// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' Coloured weapon lighting. 0%, the default, leaves the picture as
// drawn. A raised percent lights the ground by the colour of the effect
// picture the game draws for that shot: the mean of its covered texels,
// weighted by brightness. The lights stay on the card. A choice stored for
// Total Annihilation does not light Kingdoms' picture.

#include "live_battle.hpp"
#include "renderer_effects.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace {

namespace effects = oa::app::renderer_effects;
namespace settings = oa::ui::engine_settings;

constexpr int width = 24;
constexpr int height = 16;
constexpr int channels = 4;
constexpr int stride = width * channels;
/// The pixel the source sits on. A full red channel at strength 1 raises it
/// by 110, the same step a channel of 0.2 is raised by 22.
constexpr std::size_t centre = 8 * stride + 12 * channels;
constexpr uint8_t full_red = 110;

/// A palette the effect picture's indices read, held for the profile.
struct HeldPalette {
    oa::PaletteBytes bytes{};
};

oa::present::ColourTables palette_of(void* context, oa::present::PictureUse, uint8_t) {
    oa::present::ColourTables tables;
    tables.palette = static_cast<HeldPalette*>(context)->bytes;
    return tables;
}

/// The red of an effect picture, as the drawer takes it.
float effect_red(const oa::formats::gaf::RenderedFrame& art, HeldPalette& held) {
    oa::present::GameRenderProfile profile;
    profile.context = &held;
    profile.colours = palette_of;
    oa::present::scene::SpriteDraw sprite;
    sprite.frame = &art;
    sprite.use = oa::present::PictureUse::effect;
    const auto colour = oa::app::effect_picture_colour(sprite, &profile);
    return colour ? (*colour)[0] : -1.0F;
}

/// Lights a black picture at the percent Kingdoms read, in the effect's colour.
///
/// @param percent the row as Kingdoms has it, 0 to 200
/// @param red the effect picture's red, 0 to 1
/// @return the red channel under the light
uint8_t lit_red(uint32_t percent, float red) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(stride) * height, 0);
    if (percent == 0)
        return pixels[centre];
    effects::Source source;
    source.screen_x = 12;
    source.screen_y = 8;
    source.radius_pixels = 6;
    source.depth_radius = 10;
    source.red = red;
    source.light = std::min(percent, 200U) / 100.0F;
    effects::compose(
        {pixels, width, height, stride, channels}, {&source, 1}, {true, false, false}, 0
    );
    return pixels[centre];
}

} // namespace

int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    kingdoms.players_own_profile = true;
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(defaults.weapon_lighting == 0);
    OA_CHECK(
        settings::default_settings(settings::Inputs{true}).weapon_lighting ==
        settings::default_weapon_lighting
    );

    oa::formats::gaf::RenderedFrame art{};
    art.width = 1;
    art.height = 1;
    art.transparency_index = 255;
    art.pixels = {1};
    art.coverage = {1};
    HeldPalette held;
    held.bytes[1 * oa::palette_entry_bytes] = 255;
    const float red = effect_red(art, held);
    OA_CHECK(red == 1.0F);

    // A dim rim texel comes first. Brightness weights the bright core, so the
    // mean stays near it. The first covered texel alone would be under 0.04.
    oa::formats::gaf::RenderedFrame wide{};
    wide.width = 2;
    wide.height = 1;
    wide.transparency_index = 0;
    wide.pixels = {1, 2};
    wide.coverage = {1, 1};
    HeldPalette rim;
    rim.bytes[1 * oa::palette_entry_bytes] = 10;
    rim.bytes[2 * oa::palette_entry_bytes] = 255;
    const float mean = effect_red(wide, rim);
    OA_CHECK(mean > 0.9F);
    OA_CHECK(mean < 0.99F);

    // Most of Kingdoms' effects are pictures of 16-bit texels: a bright red one
    // beside one left out.
    const std::array<uint16_t, 2> texels{0xFC00, 0};
    oa::present::scene::PackedPicture packed;
    packed.pixels = texels.data();
    packed.width = 2;
    packed.height = 1;
    packed.format = oa::present::scene::PackedFormat::argb1555;
    oa::present::scene::SpriteDraw flame;
    flame.packed = &packed;
    flame.use = oa::present::PictureUse::effect;
    auto fire = oa::app::effect_picture_colour(flame, nullptr);
    OA_CHECK(fire && *fire == (std::array<float, 3>{1.0F, 0.0F, 0.0F}));
    const std::array<uint16_t, 2> faded{0xF0F0, 0x0FFF};
    packed.pixels = faded.data();
    packed.format = oa::present::scene::PackedFormat::argb4444;
    fire = oa::app::effect_picture_colour(flame, nullptr);
    OA_CHECK(fire && *fire == (std::array<float, 3>{0.0F, 1.0F, 0.0F}));
    // Smoke is too dark to give off light, and fire is not.
    OA_CHECK(oa::app::brightness_of({0.14F, 0.14F, 0.14F}) < oa::app::glowing_brightness);
    OA_CHECK(oa::app::brightness_of({0.97F, 0.40F, 0.10F}) > oa::app::glowing_brightness);
    const auto asked = oa::app::picture_lights(100, 0, 30);
    OA_CHECK(asked.settings.coloured_lighting);
    OA_CHECK(!asked.settings.wreck_glow);
    OA_CHECK(!asked.settings.heat_sizzle);
    OA_CHECK(asked.simulation_seconds == 1.0);

    oa::platform::preferences::Values totala;
    totala[std::string{settings::key::weapon_lighting_intensity}] = "100";
    const auto from_totala = settings::read_settings(totala, kingdoms, false);
    OA_CHECK(from_totala.weapon_lighting == 0);
    OA_CHECK(lit_red(from_totala.weapon_lighting, red) == 0);

    oa::platform::preferences::Values own;
    own["open-annihilation.kingdoms.weapon-lighting.intensity"] = "100";
    const auto chosen = settings::read_settings(own, kingdoms, false);
    OA_CHECK(chosen.weapon_lighting == 100);
    OA_CHECK(lit_red(chosen.weapon_lighting, red) == full_red);
    OA_CHECK(lit_red(0, red) == 0);
    return oa::test::check_exit_status();
}
