// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell selects the kit's tone set from the game record it already
// holds. The picker, which has no game yet, draws in the neutral set.
// Starting Total Annihilation or Kingdoms selects that game's set, and a
// Total Annihilation start draws the accent it has drawn. A touch HUD
// colour is read when it is used, so a later change of set changes it.
#include "oa/app/shell/tone_for_game.hpp"
#include "oa/app/touch_hud_colour.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/kit/canvas.hpp"

#include <cstdint>

namespace {

namespace kit = oa::ui::kit;
namespace platform = oa::platform;

/// Red, green and blue of one drawn accent.
struct Accent {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

/// Fills a rectangle with the active accent and reads its first pixel.
///
/// @return the pixel's red, green and blue
Accent draw_accent() {
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 4;
    surface.height = 4;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    kit::fill_rect(canvas, {0, 0, 4, 4}, kit::colour::accent);
    return {surface.rgb[0], surface.rgb[1], surface.rgb[2]};
}

/// Checks a drawn accent against the bytes a set stores, and against the
/// token a later read returns.
///
/// @param pixel the drawn pixel
/// @param red red, 0 to 255
/// @param green green, 0 to 255
/// @param blue blue, 0 to 255
void expect_accent(Accent pixel, uint8_t red, uint8_t green, uint8_t blue) {
    OA_CHECK(pixel.red == red);
    OA_CHECK(pixel.green == green);
    OA_CHECK(pixel.blue == blue);
    OA_CHECK(pixel.red == kit::colour::accent.r);
    OA_CHECK(pixel.green == kit::colour::accent.g);
    OA_CHECK(pixel.blue == kit::colour::accent.b);
}

/// The picker has no game. It draws the neutral accent.
void the_picker_draws_in_the_neutral_set() {
    oa::app::select_tone_set(nullptr);
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::neutral);
    OA_CHECK(oa::app::tone_set_for(nullptr) == kit::ToneSet::neutral);
    expect_accent(draw_accent(), 0xe7, 0xe4, 0xc3);
}

/// Starting each game the shell knows selects that game's set, and the
/// accent drawn is that set's.
void starting_each_game_selects_its_set() {
    oa::app::select_tone_set(&platform::total_annihilation());
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::total_annihilation);
    expect_accent(draw_accent(), 0x9c, 0xcc, 0x3c);

    oa::app::select_tone_set(&platform::kingdoms());
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::kingdoms);
    expect_accent(draw_accent(), 0x59, 0x34, 0x11);
}

/// The game in play is Total Annihilation, and selecting it draws the accent
/// the screens have drawn.
void a_total_annihilation_start_draws_as_before() {
    OA_CHECK(&platform::game_in_play() == &platform::total_annihilation());
    oa::app::select_tone_set(&platform::game_in_play());
    OA_CHECK(kit::active_tone_set() == kit::ToneSet::total_annihilation);
    expect_accent(draw_accent(), 0x9c, 0xcc, 0x3c);
}

/// One HUD colour, kept as the HUD keeps it, reads a new set after the set
/// changes. It is not a copy taken when the colour was made.
void the_touch_hud_colour_changes_with_the_set() {
    const oa::app::TouchHudColour ink = oa::app::touch_hud_colour(kit::hud_colour::ink);
    const oa::app::TouchHudColour panel = oa::app::touch_hud_colour(kit::hud_colour::panel);

    oa::app::select_tone_set(&platform::total_annihilation());
    const oa::ui::paint::Rgba ta_ink = ink;
    const oa::ui::paint::Rgba ta_panel = panel;
    OA_CHECK(ta_ink.r == 0x1b && ta_ink.g == 0x1e && ta_ink.b == 0x19 && ta_ink.a == 255);
    OA_CHECK(ta_panel.r == 0x1b && ta_panel.g == 0x1e && ta_panel.b == 0x19 && ta_panel.a == 217);

    oa::app::select_tone_set(&platform::kingdoms());
    const oa::ui::paint::Rgba kingdoms_ink = ink;
    const oa::ui::paint::Rgba kingdoms_panel = panel;
    OA_CHECK(
        kingdoms_ink.r == 0xf9 && kingdoms_ink.g == 0xf7 && kingdoms_ink.b == 0xdf &&
        kingdoms_ink.a == 255
    );
    OA_CHECK(
        kingdoms_panel.r == 0x54 && kingdoms_panel.g == 0x4c && kingdoms_panel.b == 0x36 &&
        kingdoms_panel.a == 217
    );
    OA_CHECK(kingdoms_ink != ta_ink);
    OA_CHECK(kingdoms_panel != ta_panel);

    oa::app::select_tone_set(nullptr);
    const oa::ui::paint::Rgba neutral_ink = ink;
    OA_CHECK(
        neutral_ink.r == 0x19 && neutral_ink.g == 0x19 && neutral_ink.b == 0x19 &&
        neutral_ink.a == 255
    );
    OA_CHECK(neutral_ink != ta_ink);
    OA_CHECK(neutral_ink != kingdoms_ink);
}

} // namespace

int main() {
    struct Restore {
        kit::ToneSet previous = kit::active_tone_set();

        ~Restore() { kit::set_active_tone_set(previous); }
    } restore;

    static_cast<void>(restore);

    the_picker_draws_in_the_neutral_set();
    starting_each_game_selects_its_set();
    a_total_annihilation_start_draws_as_before();
    the_touch_hud_colour_changes_with_the_set();
    return oa::test::check_exit_status();
}
