// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch's screens: 44-point targets, keys, a pad and a touch, the
// tones, and a translation for every label in each language the game ships.
#include "oa/ui/settings/settings.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using oa::ui::settings::Action;
using oa::ui::settings::GameShown;
using oa::ui::settings::Key;
using oa::ui::settings::OpenRequest;
using oa::ui::settings::PadButton;
using oa::ui::settings::Screen;

std::string read_file(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

bool translated(const std::string& text, const char* key) {
    const std::string header = std::string("[") + key + "]";
    const auto at = text.find(header);
    if (at == std::string::npos)
        return false;
    const auto next = text.find("\n[", at + header.size());
    const auto body = text.substr(at, next == std::string::npos ? std::string::npos : next - at);
    for (const char* lang : {"de=", "fr=", "es=", "it="}) {
        const auto pos = body.find(lang);
        if (pos == std::string::npos)
            return false;
        const auto end = body.find(';', pos + std::strlen(lang));
        if (end == std::string::npos || end == pos + std::strlen(lang))
            return false;
    }
    return true;
}

void require_key(const std::string& text, const char* key) {
    if (key == nullptr)
        return;
    OA_CHECK(translated(text, key));
}

void require_screen(const std::string& text, const Screen& screen) {
    OA_CHECK(oa::ui::settings::targets_fit(screen));
    OA_CHECK(oa::ui::kit::active_tone_set() == screen.tone);
    require_key(text, screen.title);
    require_key(text, screen.locked);
    require_key(text, screen.exit_caption);

    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[index];
        OA_CHECK(control.width >= oa::ui::settings::minimum_target);
        OA_CHECK(control.height >= oa::ui::settings::minimum_target);
        require_key(text, control.label_key);
        if (control.drawn_width > 0) {
            OA_CHECK(control.drawn_width == 32 || control.drawn_width == 24);
            OA_CHECK(control.drawn_height == control.drawn_width);
        }
    }
}

const oa::ui::settings::Control* find_control(const Screen& screen, const char* id) {
    for (int index = 0; index < screen.control_count; ++index)
        if (std::strcmp(screen.controls[index].id, id) == 0)
            return &screen.controls[index];
    return nullptr;
}

void require_at(const Screen& screen, const char* id, int x, int y, int width, int height) {
    const auto* control = find_control(screen, id);
    OA_CHECK(control != nullptr);
    if (control == nullptr)
        return;
    OA_CHECK(control->x == x);
    OA_CHECK(control->y == y);
    OA_CHECK(control->width == width);
    OA_CHECK(control->height == height);
}

void test_choice(const std::string& text) {
    const Screen choose = oa::ui::settings::open_choose_game();
    require_screen(text, choose);
    OA_CHECK(std::strcmp(choose.id, "oa_choose_game") == 0);
    OA_CHECK(choose.tone == oa::ui::kit::ToneSet::neutral);
    const oa::ui::kit::Colour neutral_ink = oa::ui::kit::colour::text;
    Screen moving = choose;
    OA_CHECK(oa::ui::settings::press_key(moving, Key::down) == Action::none);
    OA_CHECK(oa::ui::settings::press_key(moving, Key::enter) == Action::choose_kingdoms);
    Screen pad = choose;
    OA_CHECK(oa::ui::settings::press_pad(pad, PadButton::down) == Action::none);
    OA_CHECK(oa::ui::settings::press_pad(pad, PadButton::accept) == Action::choose_kingdoms);
    OA_CHECK(oa::ui::settings::press_touch(pad, 378, 260) == Action::choose_kingdoms);

    const auto menu = oa::ui::settings::open_menu("mainmenu", {});
    OA_CHECK(menu.tone == oa::ui::kit::ToneSet::kingdoms);
    OA_CHECK(!(neutral_ink == oa::ui::kit::colour::text));
}

void test_menus(const std::string& text) {
    OpenRequest both;
    both.both_installed = true;
    both.playing = GameShown::kingdoms;
    const Screen menu = oa::ui::settings::open_menu("mainmenu", both);
    require_screen(text, menu);
    OA_CHECK(std::strcmp(menu.exit_caption, "Exit to the system") == 0);
    require_at(menu, "game-switch", 6, 384, 44, 44);
    require_at(menu, "library", 542, 60, 44, 44);
    require_at(menu, "settings", 590, 60, 44, 44);
    for (const auto& control : menu.controls)
        OA_CHECK(control.drawn_width == 32 && control.drawn_height == 32);
    Screen touch = menu;
    using oa::ui::settings::press_touch;
    for (int y = 380; y < 384; ++y)
        for (int x = 6; x < 50; ++x)
            OA_CHECK(press_touch(touch, x, y) == Action::none);
    for (int y = 60; y < 104; ++y)
        for (int x = 586; x < 590; ++x)
            OA_CHECK(press_touch(touch, x, y) == Action::none);
    OA_CHECK(press_touch(touch, 6, 384) == Action::confirm_switch);
    OA_CHECK(press_touch(touch, 49, 427) == Action::confirm_switch);
    OA_CHECK(press_touch(touch, 49, 428) == Action::none);
    OA_CHECK(press_touch(touch, 542, 60) == Action::open_library);
    OA_CHECK(press_touch(touch, 585, 103) == Action::open_library);
    OA_CHECK(press_touch(touch, 590, 60) == Action::open_settings);
    OA_CHECK(press_touch(touch, 633, 103) == Action::open_settings);
    OA_CHECK(press_touch(touch, 590, 378) == Action::none);

    const Screen mirror = oa::ui::settings::open_menu("oa_ta_main_menu", both);
    require_screen(text, mirror);
    OA_CHECK(mirror.tone == oa::ui::kit::ToneSet::total_annihilation);
    auto mirror_touch = mirror;
    OA_CHECK(press_touch(mirror_touch, 590, 378) == Action::open_library);
    OA_CHECK(press_touch(mirror_touch, 633, 421) == Action::open_library);
    OA_CHECK(press_touch(mirror_touch, 634, 421) == Action::none);
    OA_CHECK(find_control(mirror, "game-switch") != nullptr);
    OA_CHECK(std::strcmp(find_control(mirror, "game-switch")->label_key, "Games") == 0);

    const Screen other = oa::ui::settings::open_menu("mainmenu1", both);
    require_screen(text, other);
    OA_CHECK(find_control(other, "game-switch") != nullptr);

    OpenRequest one = both;
    one.both_installed = false;
    const Screen alone = oa::ui::settings::open_menu("mainmenu", one);
    require_screen(text, alone);
    OA_CHECK(find_control(alone, "game-switch") == nullptr);
    OA_CHECK(find_control(alone, "library") != nullptr);

    OpenRequest match = both;
    match.during_match = true;
    const Screen f2 = oa::ui::settings::open_menu("f2menusingleplayer", match);
    require_screen(text, f2);
    const auto* f2_settings = find_control(f2, "settings");
    OA_CHECK(find_control(f2, "game-switch") == nullptr);
    OA_CHECK(f2_settings != nullptr && f2_settings->drawn_width == 24);
    OA_CHECK(f2_settings->x == 392 && f2_settings->y == 204 && f2_settings->width == 44);
    Screen f2_touch = f2;
    OA_CHECK(oa::ui::settings::press_touch(f2_touch, 395, 205) == Action::open_settings);
    require_screen(text, oa::ui::settings::open_menu("f2menuskirmish", match));
    require_screen(text, oa::ui::settings::open_menu("f2menumultiplayer", match));
    const Screen hidden = oa::ui::settings::open_menu("mainmenu", match);
    OA_CHECK(find_control(hidden, "game-switch") == nullptr);
}

void test_targets() {
    const Screen choose = oa::ui::settings::open_choose_game();
    require_at(choose, "totala-play", 102, 260, 160, 44);
    require_at(choose, "kingdoms-play", 378, 260, 160, 44);
    const auto missing = oa::ui::settings::open_choose_game(false, true);
    OA_CHECK(std::strcmp(missing.controls[0].label_key, "Locate…") == 0);
    OA_CHECK(std::strcmp(missing.controls[1].label_key, "Play") == 0);
    const auto mobile = oa::ui::settings::open_choose_game(true, false, true);
    OA_CHECK(std::strcmp(mobile.controls[0].label_key, "Play") == 0);
    OA_CHECK(std::strcmp(mobile.controls[1].label_key, "Set up…") == 0);
    OpenRequest both;
    both.both_installed = true;
    for (const char* menu : {"f2menusingleplayer", "f2menuskirmish", "f2menumultiplayer"}) {
        const Screen f2 = oa::ui::settings::open_menu(menu, both);
        const auto* settings_button = find_control(f2, "settings");
        OA_CHECK(settings_button != nullptr);
        if (settings_button != nullptr) {
            OA_CHECK(settings_button->x == 392);
            OA_CHECK(settings_button->y == 204);
            OA_CHECK(settings_button->drawn_width == 24);
            OA_CHECK(settings_button->width == 44);
            OA_CHECK(settings_button->height == 44);
        }
    }

    Screen keys = oa::ui::settings::open_choose_game();
    OA_CHECK(oa::ui::settings::press_key(keys, Key::up) == Action::none);
    OA_CHECK(keys.focus == 1);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::enter) == Action::choose_kingdoms);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::down) == Action::none);
    OA_CHECK(keys.focus == 0);
    keys.focus = 1;
    OA_CHECK(oa::ui::settings::press_key(keys, Key::up) == Action::none);
    OA_CHECK(keys.focus == 0);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::enter) == Action::choose_totala);
    // With one button hidden, focus left on its old slot must not activate it.
    keys.control_count = 1;
    keys.focus = keys.control_count;
    OA_CHECK(oa::ui::settings::press_key(keys, Key::enter) == Action::none);

    Screen touch;
    touch.control_count = 1;
    touch.controls[0].x = 0;
    touch.controls[0].y = 0;
    touch.controls[0].width = 44;
    touch.controls[0].height = 44;
    touch.controls[0].action = Action::none;
    touch.controls[1].x = 100;
    touch.controls[1].y = 100;
    touch.controls[1].width = 44;
    touch.controls[1].height = 44;
    touch.controls[1].action = Action::open_library;
    OA_CHECK(oa::ui::settings::press_touch(touch, 100, 100) == Action::none);
    Screen touch_choose = oa::ui::settings::open_choose_game();
    OA_CHECK(oa::ui::settings::press_touch(touch_choose, 102, 260) == Action::choose_totala);
    OA_CHECK(oa::ui::settings::press_touch(touch_choose, 262, 260) == Action::none);
    OA_CHECK(oa::ui::settings::press_touch(touch_choose, 102, 304) == Action::none);

    Screen fit;
    fit.control_count = 1;
    fit.controls[0].width = 43;
    fit.controls[0].height = 44;
    OA_CHECK(!oa::ui::settings::targets_fit(fit));
    fit.controls[0].width = 44;
    fit.controls[0].height = 43;
    OA_CHECK(!oa::ui::settings::targets_fit(fit));
    fit.controls[0].height = 44;
    OA_CHECK(oa::ui::settings::targets_fit(fit));

    Screen empty;
    OA_CHECK(empty.control_count == 0);
    OA_CHECK(oa::ui::settings::press_key(empty, Key::up) == Action::none);
    OA_CHECK(empty.focus == 0);
    OA_CHECK(empty.controls.size() == 3);
    empty.focus = -1;
    OA_CHECK(oa::ui::settings::press_pad(empty, PadButton::right) == Action::none);
    OA_CHECK(empty.focus == -1);

    Screen pad_step = oa::ui::settings::open_choose_game();
    pad_step.focus = 1;
    OA_CHECK(oa::ui::settings::press_pad(pad_step, PadButton::up) == Action::none);
    OA_CHECK(pad_step.focus == 0);
}

/// Draw with the same fixed glyphs on every machine, including a machine
/// without either game's fonts. Keep the entire margin and panel corners.
void check_picture(const Screen& screen, std::string_view expected) {
    namespace renderer = oa::ui::frontend_renderer;
    namespace kit = oa::ui::kit;
    renderer::TextFont font;
    font.font.nominal_height = 8;
    font.ink[1] = static_cast<uint16_t>(renderer::blend_opaque);
    for (auto& glyph : font.font.glyphs) {
        glyph = oa::formats::fnt::Glyph{
            4, 8, 0, 0, std::vector<uint8_t>(32, 1), std::vector<uint8_t>(32, 1)
        };
    }
    const kit::Fonts fonts{font, font, {}, {}};
    renderer::Surface surface;
    surface.width = 640;
    // Leave two rows below the canvas to catch any spill from the picker.
    surface.height = 482;
    surface.rgb.resize(surface.width * surface.height * 3U);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}};
    oa::ui::settings::draw_screen(screen, canvas);
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::digest_of(surface.rgb));
    const std::string digest(hex.begin(), hex.end());
    if (digest != expected)
        std::fprintf(stderr, "%s picture %s\n", screen.id, digest.c_str());
    OA_CHECK(digest == expected);
}

void test_pictures() {
    using namespace oa::ui::settings;
    check_picture(
        open_choose_game(), "bd692d4e00500ea41cce2aa210d8a0e99b571ed2828ea452d874e5f14b880d72"
    );
    check_picture(
        open_menu("mainmenu", {.both_installed = true}),
        "05424dcf1f0266070ee402f877cde0eb3ec2351b81971aa5f6e854f290872472"
    );
}

// The same mark opens the Library on the Total Annihilation main menu.
// It keeps its full size and position there, without the inset next to Resume.
void test_library_mark() {
    namespace kit = oa::ui::kit;
    auto menu = oa::ui::settings::open_menu("oa_ta_main_menu", {});
    menu.focus = -1;
    oa::ui::frontend_renderer::Surface actual;
    actual.width = 640;
    actual.height = 480;
    actual.rgb.resize(640 * 480 * 3);
    auto expected = actual;
    const kit::Fonts fonts{};
    const kit::Canvas canvas{&actual, {0, 0, 1, {}}, &fonts, {}};
    const kit::Canvas reference{&expected, {0, 0, 1, {}}, &fonts, {}};
    oa::ui::settings::draw_screen(menu, canvas);
    kit::draw_oa_button(kit::placed_at(reference, {596, 384}), 32, kit::OaButtonState::idle);
    OA_CHECK(actual.rgb == expected.rgb);
}

void test_refusals() {
    using namespace oa::ui::settings;
    OpenRequest menu{.during_match = true, .command_line_chose = true};
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::during_match);
    menu.during_match = false;
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::command_line);
    menu.command_line_chose = false;
    OA_CHECK(menu.may_switch(GameShown::totala) == SwitchRefusal::already_there);
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::missing_install);
    menu.both_installed = true;
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::none);
}

void test_overlay() {
    using namespace oa::ui::settings;
    int switches = 0;
    SwitchHooks hooks;
    hooks.request = {.both_installed = true, .playing = GameShown::kingdoms};
    hooks.context = &switches;
    hooks.press = [](void* p, oa::ui::library::GameSlot game) {
        OA_CHECK(game == oa::ui::library::GameSlot::totala);
        ++*static_cast<int*>(p);
        return true;
    };
    set_switch_hooks(hooks);
    Overlay overlay;
    OA_CHECK(hooks.request.may_switch(GameShown::kingdoms) == SwitchRefusal::already_there);
    OA_CHECK(!press_game(oa::ui::library::GameSlot::kingdoms, false, current_games()));
    overlay.open_menu("mainmenu");
    OA_CHECK(overlay.viewport().x == 640 && overlay.viewport().y == 480);
    OA_CHECK(!overlay.modal());
    int marked = 0;
    overlay.draw(&marked, [](void* count, int x, int y, uint8_t, uint8_t, uint8_t) {
        OA_CHECK(x >= 0 && x < 640 && y >= 0 && y < 480);
        ++*static_cast<int*>(count);
    });
    OA_CHECK(marked > 0);
    OA_CHECK(overlay.screen().focus == -1);
    OA_CHECK(!overlay.key(Key::enter));
    OA_CHECK(overlay.hover(6, 384) && overlay.screen().focus == 0);
    OA_CHECK(!overlay.hover(49, 427));
    OA_CHECK(overlay.hover(50, 427) && overlay.screen().focus == -1);
    OA_CHECK(!overlay.touch(50, 427));
    OA_CHECK(!overlay.touch(6, 383));
    OA_CHECK(!overlay.touch(5, 384));
    for (const auto* name : {"mainmenu", "mainmenu1"}) {
        overlay.open_menu(name);
        oa::ui::kit::Interaction focus;
        focus.focused = 1;
        const auto buttons = oa::ui::kit::automation_entries(overlay.controls(), focus);
        OA_CHECK(buttons.size() == 3);
        OA_CHECK(buttons.at(0).name == "game-switch");
        OA_CHECK(buttons.at(1).name == "library" && buttons.at(1).focused);
        OA_CHECK(buttons.at(2).name == "settings");
        OA_CHECK(buttons.at(0).label == "Play Total Annihilation");
        OA_CHECK(buttons.at(1).label == "Library / Games");
        OA_CHECK(buttons.at(2).label == "Open Annihilation settings");
        OA_CHECK(overlay.key(Key::tab) && overlay.screen().focus == 0);
        OA_CHECK(overlay.pad(PadButton::right) && overlay.screen().focus == 1);
        OA_CHECK(overlay.help_text() == "Library");
        OA_CHECK(overlay.key(Key::enter));
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_library");
        OA_CHECK(!overlay.controls().controls.empty());
        OA_CHECK(overlay.key(Key::escape) && overlay.screen().focus == 1);
        OA_CHECK(overlay.key(Key::tab) && overlay.screen().focus == 2);
        OA_CHECK(overlay.pad(PadButton::accept));
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
        OA_CHECK(oa::ui::kit::active_tone_set() == oa::ui::kit::ToneSet::kingdoms);
        OA_CHECK(!overlay.controls().controls.empty());
        OA_CHECK(overlay.pad(PadButton::cancel) && overlay.screen().focus == 2);
        OA_CHECK(overlay.key(Key::right) && overlay.screen().focus == 0);
        OA_CHECK(overlay.pad(PadButton::left) && overlay.screen().focus == 2);
        OA_CHECK(overlay.key(Key::left) && overlay.screen().focus == 1);
        OA_CHECK(overlay.touch(6, 384));
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_confirm_switch");
        OA_CHECK(overlay.key(Key::enter) && !overlay.switching());
        OA_CHECK(!overlay.modal() && overlay.screen().focus == 0);
        OA_CHECK(overlay.touch(49, 427));
        OA_CHECK(overlay.key(Key::escape) && !overlay.switching());
    }
    OA_CHECK(switches == 0);
    OA_CHECK(overlay.pad(PadButton::accept));
    OA_CHECK(overlay.key(Key::right));
    OA_CHECK(overlay.key(Key::enter) && overlay.switching() && switches == 1);
    overlay.open_menu("f2menuskirmish", {640, 480}, {-20, 66});
    const auto& shifted = overlay.screen();
    OA_CHECK(shifted.control_count == 1);
    OA_CHECK(shifted.controls[0].x == 372 && shifted.controls[0].y == 270);
    OA_CHECK(shifted.controls[1].x == 0 && shifted.controls[1].y == 0);
    overlay.open_menu("f2menuskirmish");
    OA_CHECK(overlay.handle(Action::open_settings));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(std::string_view(overlay.screen().id) == "f2menuskirmish");
    OA_CHECK(overlay.touch(392, 204));
    OA_CHECK(!overlay.modal());
    OA_CHECK(overlay.release(392, 204));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
    OA_CHECK(overlay.touch(361, 212));
    OA_CHECK(!overlay.switching() && switches == 1);
    OA_CHECK(overlay.release(361, 212));
    OA_CHECK(!overlay.switching() && switches == 1);
    hooks.request.both_installed = false;
    set_switch_hooks(hooks);
    overlay.open_menu("mainmenu");
    OA_CHECK(overlay.screen().control_count == 2);
    OA_CHECK(overlay.pad(PadButton::right) && overlay.help_text() == "Library");
    OA_CHECK(overlay.touch(633, 103));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(overlay.touch(542, 60));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_library");
    OA_CHECK(overlay.key(Key::tab));
    OA_CHECK(overlay.key(Key::enter));
    OA_CHECK(overlay.switching() && switches == 2);
    hooks.request.command_line_chose = true;
    set_switch_hooks(hooks);
    OA_CHECK(!press_game(oa::ui::library::GameSlot::totala, false, current_games()));
    set_switch_hooks({});
    OA_CHECK(!press_game(oa::ui::library::GameSlot::totala, false, current_games()));
    OA_CHECK(switches == 2);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2)
        return 1;
    const std::string text = read_file(argv[1]);
    OA_CHECK(!text.empty());
    test_choice(text);
    test_menus(text);
    test_targets();
    test_pictures();
    test_library_mark();
    test_refusals();
    test_overlay();
    return oa::test::check_exit_status();
}
