// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each game in each state, reached by a key, a pad, a pointer and a finger:
// the game's first screen, the demo's first screen, or the game files screen.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace {

namespace picker = oa::ui::game_picker;
namespace kit = oa::ui::kit;

/// One machine, and where each card's two buttons go.
struct Case {
    picker::Installs installs;
    const char* totala_state{};
    const char* kingdoms_state{};
    picker::Action totala_main{};
    picker::Place totala_main_place{};
    picker::Action totala_demo{};
    picker::Place totala_demo_place{};
    picker::Action kingdoms_main{};
    picker::Place kingdoms_main_place{};
    picker::Action kingdoms_demo{};
    picker::Place kingdoms_demo_place{};
};

void by_key(picker::Installs installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == index);
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == want);
    auto again = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_key(again, picker::Key::down) == picker::Action::none);
    OA_CHECK(picker::press_key(again, picker::Key::space) == want);
}

void by_pad(picker::Installs installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    for (int step = 0; step < index; ++step)
        OA_CHECK(picker::press_pad(screen, picker::PadButton::right) == picker::Action::none);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::accept) == want);
}

void by_pointer(picker::Installs installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
    OA_CHECK(picker::press_pointer(screen, control.x + 1, control.y + 1) == want);
}

void by_touch(picker::Installs installs, int index, picker::Action want) {
    auto screen = picker::open(installs);
    const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
    OA_CHECK(picker::press_touch(screen, control.x + 1, control.y + 1) == want);
}

void reaches(picker::Action action, picker::Place place) {
    OA_CHECK(picker::place_of(action) == place);
}

void one_case(const Case& item) {
    const picker::Screen screen = picker::open(item.installs);
    OA_CHECK(std::string_view(screen.id) == "oa_choose_game");
    OA_CHECK(screen.tone == kit::ToneSet::neutral);
    OA_CHECK(screen.cards[0].game == picker::Game::total_annihilation);
    OA_CHECK(std::string_view(screen.cards[0].name) == "Total Annihilation");
    OA_CHECK(screen.cards[1].game == picker::Game::kingdoms);
    OA_CHECK(std::string_view(screen.cards[1].name) == "Total Annihilation: Kingdoms");
    OA_CHECK(
        std::string_view(picker::state_english(screen.cards[0].presence)) == item.totala_state
    );
    OA_CHECK(
        std::string_view(picker::state_english(screen.cards[1].presence)) == item.kingdoms_state
    );
    OA_CHECK(screen.cards.size() == 2);
    OA_CHECK(screen.controls.size() == 4);
    OA_CHECK(screen.control_count == 4);
    OA_CHECK(picker::targets_fit(screen));
    OA_CHECK(std::string_view(screen.controls[0].id) == "totala-play");
    OA_CHECK(screen.controls[0].x == 102);
    OA_CHECK(screen.controls[0].y == 260);
    OA_CHECK(screen.controls[0].width == 160);
    OA_CHECK(screen.controls[0].height == 44);
    OA_CHECK(std::string_view(screen.controls[1].id) == "kingdoms-play");
    OA_CHECK(screen.controls[1].x == 378);
    OA_CHECK(screen.controls[1].y == 260);
    OA_CHECK(screen.controls[1].width == 160);
    OA_CHECK(screen.controls[1].height == 44);
    OA_CHECK(std::string_view(screen.controls[2].id) == "totala-demo");
    OA_CHECK(screen.controls[2].x == 102);
    OA_CHECK(screen.controls[2].y == 312);
    OA_CHECK(std::string_view(screen.controls[3].id) == "kingdoms-demo");
    OA_CHECK(screen.controls[3].x == 378);
    OA_CHECK(screen.controls[3].y == 312);
    for (int index = 0; index < screen.control_count; ++index) {
        const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
        OA_CHECK(control.width >= 44);
        OA_CHECK(control.height >= 44);
        OA_CHECK(std::string_view(picker::caption_english(control.caption)).size() > 0);
    }
    reaches(item.totala_main, item.totala_main_place);
    reaches(item.totala_demo, item.totala_demo_place);
    reaches(item.kingdoms_main, item.kingdoms_main_place);
    reaches(item.kingdoms_demo, item.kingdoms_demo_place);
    const picker::Action actions[] = {
        item.totala_main, item.kingdoms_main, item.totala_demo, item.kingdoms_demo
    };
    for (int index = 0; index < 4; ++index) {
        OA_CHECK(screen.controls[static_cast<std::size_t>(index)].action == actions[index]);
        by_key(item.installs, index, actions[index]);
        by_pad(item.installs, index, actions[index]);
        by_pointer(item.installs, index, actions[index]);
        by_touch(item.installs, index, actions[index]);
    }
}

picker::Installs
machine(bool totala_full, bool kingdoms_full, bool totala_demo, bool kingdoms_demo) {
    picker::Installs installs;
    installs.totala_full = totala_full;
    installs.kingdoms_full = kingdoms_full;
    installs.totala_demo = totala_demo;
    installs.kingdoms_demo = kingdoms_demo;
    return installs;
}

/// Full install, demo only, and neither, for each game.
void each_state_of_each_game() {
    using enum picker::Place;
    const Case cases[] = {
        {
            machine(true, true, false, false),
            "Found",
            "Found",
            picker::Action::play_totala,
            totala_first,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::play_kingdoms,
            kingdoms_first,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(true, true, true, true),
            "Found",
            "Found",
            picker::Action::play_totala,
            totala_first,
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_kingdoms,
            kingdoms_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
        },
        {
            machine(false, false, false, false),
            "Not found",
            "Not found",
            picker::Action::locate_totala,
            game_files,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::locate_kingdoms,
            game_files,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(false, false, true, true),
            "Demo only",
            "Demo only",
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
        },
        {
            machine(true, false, false, false),
            "Found",
            "Not found",
            picker::Action::play_totala,
            totala_first,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::locate_kingdoms,
            game_files,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(false, true, true, false),
            "Demo only",
            "Found",
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_totala_demo,
            totala_demo_first,
            picker::Action::play_kingdoms,
            kingdoms_first,
            picker::Action::installer_kingdoms,
            installer_chooser,
        },
        {
            machine(false, false, false, true),
            "Not found",
            "Demo only",
            picker::Action::locate_totala,
            game_files,
            picker::Action::installer_totala,
            installer_chooser,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
            picker::Action::play_kingdoms_demo,
            kingdoms_demo_first,
        },
    };
    for (const Case& item : cases)
        one_case(item);
}

/// A missing game on a phone says Set up….
void a_phone_says_set_up() {
    picker::Installs installs;
    installs.phone = true;
    const picker::Screen screen = picker::open(installs);
    OA_CHECK(screen.controls[0].caption == picker::ButtonCaption::set_up);
    OA_CHECK(std::string_view(picker::caption_english(screen.controls[0].caption)) == "Set up…");
    OA_CHECK(screen.controls[1].caption == picker::ButtonCaption::set_up);
    OA_CHECK(screen.controls[2].caption == picker::ButtonCaption::play_demo);
    OA_CHECK(
        std::string_view(picker::caption_english(screen.controls[2].caption)) == "Play the Demo"
    );
}

/// The running choice check's point hits Kingdoms Play. A pointer stops at
/// the button's edge. A finger reaches past it, and no further than that.
void pointer_and_finger() {
    const picker::Installs both = machine(true, true, false, false);
    auto screen = picker::open(both);
    OA_CHECK(picker::press_pointer(screen, 537, 303) == picker::Action::play_kingdoms);
    OA_CHECK(picker::press_touch(screen, 537, 303) == picker::Action::play_kingdoms);
    screen = picker::open(both);
    OA_CHECK(picker::press_pointer(screen, 538, 303) == picker::Action::none);
    OA_CHECK(picker::press_touch(screen, 538, 303) == picker::Action::play_kingdoms);
    screen = picker::open(both);
    OA_CHECK(picker::press_touch(screen, 559, 260) == picker::Action::play_kingdoms);
    screen = picker::open(both);
    OA_CHECK(picker::press_touch(screen, 560, 260) == picker::Action::none);
    screen = picker::open(both);
    OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == 1);
    OA_CHECK(picker::press_key(screen, picker::Key::left) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    screen = picker::open(both);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::right) == picker::Action::none);
    OA_CHECK(screen.focus == 1);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::left) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::left) == picker::Action::none);
    OA_CHECK(screen.focus == 3);
    OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    screen.focus = 3;
    OA_CHECK(picker::press_key(screen, picker::Key::right) == picker::Action::none);
    OA_CHECK(screen.focus == 0);
    screen.focus = -1;
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::none);
    screen.focus = screen.control_count;
    OA_CHECK(picker::press_key(screen, picker::Key::enter) == picker::Action::none);
    screen = picker::open(both);
    OA_CHECK(picker::press_key(screen, picker::Key::left) == picker::Action::none);
    OA_CHECK(screen.focus == 3);
    OA_CHECK(picker::press_key(screen, picker::Key::escape) == picker::Action::cancel);
    OA_CHECK(picker::place_of(picker::Action::cancel) == picker::Place::cancel);
    screen = picker::open(both);
    OA_CHECK(picker::press_pad(screen, picker::PadButton::cancel) == picker::Action::cancel);
}

/// The band is the neutral token. Changing the set afterwards changes the
/// token and leaves the drawn pixel.
void the_band_is_neutral() {
    kit::set_active_tone_set(kit::ToneSet::total_annihilation);
    const kit::Colour totala = kit::colour::band.get();
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 640;
    surface.height = 480;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    const picker::Screen screen = picker::open(machine(true, true, false, false));
    picker::draw(screen, canvas);
    const kit::Colour neutral = kit::colour::band.get();
    OA_CHECK(!(neutral == totala));
    OA_CHECK(surface.rgb[0] == neutral.r);
    OA_CHECK(surface.rgb[1] == neutral.g);
    OA_CHECK(surface.rgb[2] == neutral.b);
    kit::set_active_tone_set(kit::ToneSet::total_annihilation);
    const kit::Colour later = kit::colour::band.get();
    OA_CHECK(later == totala);
    OA_CHECK(surface.rgb[0] == neutral.r);
    OA_CHECK(surface.rgb[1] == neutral.g);
    OA_CHECK(surface.rgb[2] == neutral.b);
    OA_CHECK(surface.rgb[0] != later.r || surface.rgb[1] != later.g || surface.rgb[2] != later.b);
}

std::size_t pixel_at(const oa::ui::frontend_renderer::Surface& surface, int x, int y) {
    return (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * 3U;
}

bool painted(const oa::ui::frontend_renderer::Surface& surface, int x, int y, kit::Colour colour) {
    const std::size_t at = pixel_at(surface, x, y);
    return surface.rgb[at] == colour.r && surface.rgb[at + 1] == colour.g &&
           surface.rgb[at + 2] == colour.b;
}

bool untouched(const oa::ui::frontend_renderer::Surface& surface, int x, int y) {
    const std::size_t at = pixel_at(surface, x, y);
    return surface.rgb[at] == 1 && surface.rgb[at + 1] == 1 && surface.rgb[at + 2] == 1;
}

oa::ui::frontend_renderer::Surface picture(int width, int height) {
    oa::ui::frontend_renderer::Surface surface;
    surface.width = static_cast<uint32_t>(width);
    surface.height = static_cast<uint32_t>(height);
    surface.rgb.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U, 1);
    return surface;
}

/// The picture is the neutral band, two panels, and the two button faces.
/// A pixel past the band, a third card, and a moved corner or ring stays
/// the colour the surface started as, or the colour underneath.
void the_picture_holds_two_cards() {
    auto surface = picture(700, 520);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    const picker::Screen screen = picker::open(machine(true, true, false, false));
    picker::draw(screen, canvas);
    OA_CHECK(painted(surface, 639, 0, kit::colour::band.get()));
    OA_CHECK(untouched(surface, 640, 0));
    OA_CHECK(painted(surface, 0, 479, kit::colour::band.get()));
    OA_CHECK(untouched(surface, 0, 480));
    OA_CHECK(painted(surface, 604, 100, kit::colour::band.get()));
    OA_CHECK(untouched(surface, 650, 100));
    OA_CHECK(painted(surface, 182, 200, kit::colour::panel.get()));
    OA_CHECK(painted(surface, 182, 78, kit::colour::accent.get()));
    OA_CHECK(painted(surface, 58, 79, kit::colour::accent.get()));
    OA_CHECK(painted(surface, 60, 79, kit::colour::accent.get()));
    OA_CHECK(painted(surface, 100, 282, kit::colour::focus.get()));
    OA_CHECK(painted(surface, 110, 282, kit::colour::accent_light.get()));
    OA_CHECK(painted(surface, 110, 334, kit::colour::filled.get()));
}

/// A button exactly 44 points wide is drawn.
void a_target_of_44_is_drawn() {
    picker::Screen screen = picker::open(machine(true, false, false, false));
    screen.controls[0].width = 44;
    auto surface = picture(4, 4);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    bool refused = false;
    try {
        picker::draw(screen, canvas);
    } catch (const std::logic_error&) {
        refused = true;
    }
    OA_CHECK(!refused);
}

int ink_in(const oa::ui::frontend_renderer::Surface& surface, int x, int y, int width, int height) {
    const kit::Colour panel = kit::colour::panel.get();
    int ink = 0;
    for (int row = y; row < y + height; ++row) {
        for (int column = x; column < x + width; ++column) {
            if (!painted(surface, column, row, panel))
                ++ink;
        }
    }
    return ink;
}

/// Kingdoms' name is the longer line, so its card holds more ink.
void the_longer_name_draws_more_ink() {
    const std::unique_ptr<oa::platform::text_font::FontStack> fonts =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    OA_CHECK(fonts != nullptr);
    if (!fonts)
        return;
    kit::Fonts type;
    type.modern = fonts.get();
    auto surface = picture(700, 520);
    kit::Canvas canvas{&surface, {0, 0, 1, {}}, &type, {}};
    picker::draw(picker::open(machine(true, true, false, false)), canvas);
    const int left = ink_in(surface, 52, 96, 260, 32);
    const int right = ink_in(surface, 328, 96, 260, 32);
    OA_CHECK(left > 0);
    OA_CHECK(left < right);
}

/// A hit under 44 points is refused.
void a_short_target_is_refused() {
    picker::Screen screen = picker::open(machine(true, false, false, false));
    screen.controls[0].height = 28;
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 4;
    surface.height = 4;
    surface.rgb.assign(12, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, nullptr, {}};
    bool refused = false;
    try {
        picker::draw(screen, canvas);
    } catch (const std::logic_error&) {
        refused = true;
    }
    OA_CHECK(refused);
}

} // namespace

int main() {
    each_state_of_each_game();
    a_phone_says_set_up();
    pointer_and_finger();
    the_band_is_neutral();
    the_picture_holds_two_cards();
    a_target_of_44_is_drawn();
    the_longer_name_draws_more_ink();
    a_short_target_is_refused();
    return oa::test::check_exit_status();
}
