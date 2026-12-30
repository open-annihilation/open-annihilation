// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' Heat distortion. 0%, the default, leaves the picture as drawn.
// 100% moves the pixel under a hot effect two columns toward the crest of
// the heat wave, the same step a strength of 1 moves it. The wave moves
// with the simulation's seconds. A choice stored for Total Annihilation
// does not shimmer Kingdoms' picture.

#include "live_battle.hpp"
#include "renderer_effects.hpp"
#include "renderer_live_lights.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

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
constexpr std::size_t centre = 8 * stride + 12 * channels;
/// A ramp of 20 + column * 7. At strength 1 the centre takes the column two
/// to its right: 20 + 14 * 7.
constexpr uint8_t still_red = 104;
constexpr uint8_t moved_red = 118;
/// The crest used where a source at row 8 moves the centre by whole pixels.
constexpr float crest = 1.57079632679F - 8 * 0.55F;

uint8_t heated_red(uint32_t percent) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(stride) * height, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x)
            pixels[static_cast<std::size_t>(y * stride + x * channels)] =
                static_cast<uint8_t>(20 + x * 7);
    }
    if (percent == 0)
        return pixels[centre];
    effects::Source source;
    source.screen_x = 12;
    source.screen_y = 8;
    source.radius_pixels = 6;
    source.depth_radius = 10;
    source.heat = std::min(percent, 200U) / 100.0F;
    source.phase = crest;
    effects::compose(
        {pixels, width, height, stride, channels}, {&source, 1}, {false, false, true}, 0
    );
    return pixels[centre];
}

/// The heat wave's phase at a simulation tick, as the card's lights pass
/// packs it from the drawer's clock.
float packed_phase(uint32_t tick) {
    const auto asked = oa::app::picture_lights(0, 100, tick);
    effects::Source source;
    source.screen_x = 12;
    source.screen_y = 8;
    source.radius_pixels = 6;
    source.depth_radius = 10;
    source.heat = 1;
    source.phase = crest;
    oa::app::renderer_live_lights::Table table;
    oa::app::renderer_live_lights::pack(
        {&source, 1}, asked.settings, asked.simulation_seconds, width, height, table
    );
    if (table.count != 1 || table.lights.size() < 7)
        return 0;
    return table.lights[6];
}

} // namespace

int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    kingdoms.players_own_profile = true;
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(defaults.heat_distortion == 0);
    OA_CHECK(
        settings::default_settings(settings::Inputs{true}).heat_distortion ==
        settings::default_heat_distortion
    );

    oa::platform::preferences::Values totala;
    totala[std::string{settings::key::heat_distortion_intensity}] = "100";
    const auto from_totala = settings::read_settings(totala, kingdoms, false);
    OA_CHECK(from_totala.heat_distortion == 0);
    OA_CHECK(heated_red(from_totala.heat_distortion) == still_red);

    oa::platform::preferences::Values own;
    own["open-annihilation.kingdoms.heat-distortion.intensity"] = "100";
    const auto chosen = settings::read_settings(own, kingdoms, false);
    OA_CHECK(chosen.heat_distortion == 100);
    OA_CHECK(heated_red(chosen.heat_distortion) == moved_red);
    OA_CHECK(heated_red(0) == still_red);

    const auto still = oa::app::picture_lights(0, 0, 30);
    OA_CHECK(!still.settings.heat_sizzle);
    OA_CHECK(!still.settings.wreck_glow);
    OA_CHECK(still.simulation_seconds == 1.0);
    const float at_zero = packed_phase(0);
    const float at_one_second = packed_phase(30);
    OA_CHECK(at_zero == crest);
    OA_CHECK(at_one_second != at_zero);
    OA_CHECK(at_one_second != 0.0F);
    return oa::test::check_exit_status();
}
