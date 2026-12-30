// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The usual view, from above. With every graphics row at Kingdoms' default
// the card scene draws it. Choosing one of those rows draws the live picture
// instead, which is what can show the row. A choice stored for Total
// Annihilation does not.

#include "oa/app/shell/live_picture.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <string>

namespace {

namespace settings = oa::ui::engine_settings;

/// Farther out than unit size, so dots have begun.
constexpr float far_zoom = 0.1F;
/// Nearer than unit size, so dots have not begun.
constexpr float near_zoom = 0.2F;

/// The rows draw_walked hands to the live picture, from the settings and the zoom.
oa::app::LiveRows rows_of(const settings::EngineSettings& chosen, float zoom) {
    return {
        chosen.new_unit_shadows,
        chosen.explosion_flash != settings::ExplosionFlash::full,
        chosen.weapon_lighting != 0,
        chosen.heat_distortion != 0,
        chosen.fog_of_war == settings::FogOfWar::smooth,
        oa::app::far_unit_marker_pixels(
            chosen.zoomed_out_units == settings::ZoomedOutUnits::dots,
            zoom,
            settings::zoomed_out_zoom(chosen.zoomed_out_after)
        ) != 0.0F,
        chosen.lighter_far_units,
    };
}

bool draws_live(const settings::EngineSettings& chosen, float zoom) {
    return oa::app::rows_need_live_picture(rows_of(chosen, zoom));
}

settings::EngineSettings read_own(const char* key, const char* value) {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    kingdoms.players_own_profile = true;
    oa::platform::preferences::Values own;
    own[std::string("open-annihilation.kingdoms.") + key] = value;
    return settings::read_settings(own, kingdoms, false);
}

} // namespace

int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    kingdoms.players_own_profile = true;
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(!draws_live(defaults, far_zoom));
    OA_CHECK(!draws_live(defaults, near_zoom));

    oa::platform::preferences::Values totala;
    totala[std::string{settings::key::new_unit_shadows}] = "1";
    totala[std::string{settings::key::explosion_flash}] = "off";
    totala[std::string{settings::key::weapon_lighting_intensity}] = "100";
    totala[std::string{settings::key::heat_distortion_intensity}] = "100";
    totala[std::string{settings::key::fog_of_war}] = "smooth";
    totala[std::string{settings::key::zoomed_out_units}] = "dots";
    totala[std::string{settings::key::lighter_far_units}] = "1";
    OA_CHECK(!draws_live(settings::read_settings(totala, kingdoms, false), far_zoom));

    OA_CHECK(draws_live(read_own("new-unit-shadows", "1"), near_zoom));
    OA_CHECK(draws_live(read_own("explosion-flash", "reduced"), near_zoom));
    OA_CHECK(draws_live(read_own("explosion-flash", "off"), near_zoom));
    OA_CHECK(!draws_live(read_own("explosion-flash", "full"), near_zoom));
    OA_CHECK(draws_live(read_own("weapon-lighting.intensity", "100"), near_zoom));
    OA_CHECK(!draws_live(read_own("weapon-lighting.intensity", "0"), near_zoom));
    OA_CHECK(draws_live(read_own("heat-distortion.intensity", "100"), near_zoom));
    OA_CHECK(draws_live(read_own("fog-of-war", "smooth"), near_zoom));
    OA_CHECK(!draws_live(read_own("fog-of-war", "classic"), near_zoom));
    OA_CHECK(draws_live(read_own("lighter-far-units", "1"), near_zoom));
    OA_CHECK(draws_live(read_own("zoomed-out-units", "dots"), far_zoom));
    OA_CHECK(!draws_live(read_own("zoomed-out-units", "dots"), near_zoom));

    OA_CHECK(!oa::app::rows_need_live_picture({}));
    OA_CHECK(oa::app::rows_need_live_picture({true, false, false, false, false, false, false}));
    OA_CHECK(oa::app::rows_need_live_picture({false, true, false, false, false, false, false}));
    OA_CHECK(oa::app::rows_need_live_picture({false, false, true, false, false, false, false}));
    OA_CHECK(oa::app::rows_need_live_picture({false, false, false, true, false, false, false}));
    OA_CHECK(oa::app::rows_need_live_picture({false, false, false, false, true, false, false}));
    OA_CHECK(oa::app::rows_need_live_picture({false, false, false, false, false, true, false}));
    OA_CHECK(oa::app::rows_need_live_picture({false, false, false, false, false, false, true}));
    return oa::test::check_exit_status();
}
