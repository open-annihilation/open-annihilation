// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch's screens: 44-point targets, keys, a pad and a touch, the
// tones, and a translation for every label in each language the game ships.
#include "oa/ui/settings/settings.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer.hpp"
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
    require_key(text, screen.message);
    require_key(text, screen.locked);
    require_key(text, screen.exit_caption);
    require_key(text, screen.playing_badge);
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

    const Screen box = oa::ui::settings::open_switch_box(GameShown::kingdoms);
    require_screen(text, box);
    OA_CHECK(box.tone == oa::ui::kit::ToneSet::kingdoms);
    const oa::ui::kit::Colour kingdoms_ink = oa::ui::kit::colour::text;
    OA_CHECK(!(neutral_ink == kingdoms_ink));
    Screen confirm = box;
    OA_CHECK(oa::ui::settings::press_key(confirm, Key::right) == Action::none);
    OA_CHECK(oa::ui::settings::press_key(confirm, Key::enter) == Action::confirm_switch);
    Screen touched = box;
    OA_CHECK(oa::ui::settings::press_touch(touched, 321, 271) == Action::confirm_switch);
    OA_CHECK(oa::ui::settings::press_key(confirm, Key::escape) == Action::cancel);
    OA_CHECK(
        std::strcmp(
            box.message,
            "Kingdoms closes. Total Annihilation starts at its main menu. Each "
            "game keeps its own settings, saved games and recordings."
        ) == 0
    );
}

void test_menus(const std::string& text) {
    OpenRequest both;
    both.both_installed = true;
    both.playing = GameShown::kingdoms;
    const Screen menu = oa::ui::settings::open_menu("mainmenu", both);
    require_screen(text, menu);
    OA_CHECK(std::strcmp(menu.exit_caption, "Exit to the system") == 0);
    const auto* sw = find_control(menu, "game-switch");
    const auto* settings = find_control(menu, "settings");
    OA_CHECK(sw != nullptr && settings != nullptr);
    OA_CHECK(sw != nullptr && std::strcmp(sw->label_key, "Play Total Annihilation") == 0);
    OA_CHECK(sw->x == 6 && sw->y == 378 && sw->width == 44 && sw->height == 44);
    OA_CHECK(sw->drawn_width == 32);
    OA_CHECK(settings->x == 590 && settings->y == 378 && settings->drawn_width == 32);
    Screen keys = menu;
    OA_CHECK(oa::ui::settings::press_key(keys, Key::enter) == Action::ask_switch);
    OA_CHECK(oa::ui::settings::press_pad(keys, PadButton::accept) == Action::ask_switch);
    Screen menu_touch = menu;
    OA_CHECK(oa::ui::settings::press_touch(menu_touch, 591, 379) == Action::open_settings);

    const Screen mirror = oa::ui::settings::open_menu("oa_ta_main_menu", both);
    require_screen(text, mirror);
    OA_CHECK(mirror.tone == oa::ui::kit::ToneSet::total_annihilation);
    OA_CHECK(find_control(mirror, "game-switch") != nullptr);
    OA_CHECK(
        std::strcmp(
            find_control(mirror, "game-switch")->label_key, "Play Total Annihilation: Kingdoms"
        ) == 0
    );

    const Screen other = oa::ui::settings::open_menu("mainmenu1", both);
    require_screen(text, other);
    OA_CHECK(find_control(other, "game-switch") != nullptr);

    OpenRequest one = both;
    one.both_installed = false;
    const Screen alone = oa::ui::settings::open_menu("mainmenu", one);
    require_screen(text, alone);
    OA_CHECK(find_control(alone, "game-switch") == nullptr);
    OA_CHECK(find_control(alone, "settings") != nullptr);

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

void test_games(const std::string& text) {
    OpenRequest request;
    request.both_installed = true;
    request.playing = GameShown::kingdoms;
    const Screen games = oa::ui::settings::open_games(request);
    require_screen(text, games);
    OA_CHECK(std::strcmp(games.id, "oa_settings__games") == 0);
    OA_CHECK(games.tone == oa::ui::kit::ToneSet::kingdoms);
    OA_CHECK(games.locked == nullptr);
    Screen play = games;
    require_at(play, "totala-play", 360, 210, 196, 44);
    OA_CHECK(oa::ui::settings::press_key(play, Key::enter) == Action::play_this_game);
    OA_CHECK(oa::ui::settings::press_pad(play, PadButton::down) == Action::none);
    OA_CHECK(oa::ui::settings::press_pad(play, PadButton::accept) == Action::cancel);
    request.playing = GameShown::totala;
    const Screen ta_games = oa::ui::settings::open_games(request);
    require_screen(text, ta_games);
    OA_CHECK(ta_games.tone == oa::ui::kit::ToneSet::total_annihilation);
    OA_CHECK(ta_games.message == nullptr);
    OA_CHECK(find_control(ta_games, "kingdoms-play")->action == Action::play_this_game);
    request.playing = GameShown::kingdoms;

    OpenRequest locked = request;
    locked.during_match = true;
    const Screen during = oa::ui::settings::open_games(locked);
    require_screen(text, during);
    OA_CHECK(
        std::strcmp(during.locked, "Locked during a game. Switch games from the main menu.") == 0
    );
    OA_CHECK(find_control(during, "totala-play")->action == Action::none);

    OpenRequest commanded = request;
    commanded.command_line_chose = true;
    commanded.both_installed = false;
    const Screen command = oa::ui::settings::open_games(commanded);
    require_screen(text, command);
    OA_CHECK(command.message == nullptr);
    OA_CHECK(command.controls[0].action == Action::none);
    OA_CHECK(std::strcmp(command.controls[0].label_key, "Play this game") == 0);
    OA_CHECK(std::strcmp(command.locked, "The command line chose this run's game.") == 0);

    OpenRequest phone;
    phone.playing = GameShown::totala;
    phone.phone = true;
    const Screen locate = oa::ui::settings::open_games(phone);
    require_screen(text, locate);
    OA_CHECK(std::strcmp(find_control(locate, "kingdoms-play")->label_key, "Set up…") == 0);
    OpenRequest desktop = phone;
    desktop.phone = false;
    OA_CHECK(
        std::strcmp(
            find_control(oa::ui::settings::open_games(desktop), "kingdoms-play")->label_key,
            "Locate…"
        ) == 0
    );

    const Screen choose = oa::ui::settings::open_choose_game();
    require_at(choose, "totala-play", 102, 260, 160, 44);
    require_at(choose, "kingdoms-play", 378, 260, 160, 44);
    const auto missing = oa::ui::settings::open_choose_game(false, true);
    OA_CHECK(std::strcmp(missing.controls[0].label_key, "Locate…") == 0);
    OA_CHECK(std::strcmp(missing.controls[1].label_key, "Play") == 0);
    const auto mobile = oa::ui::settings::open_choose_game(true, false, true);
    OA_CHECK(std::strcmp(mobile.controls[0].label_key, "Play") == 0);
    OA_CHECK(std::strcmp(mobile.controls[1].label_key, "Set up…") == 0);
    const Screen leaving = oa::ui::settings::open_switch_box(GameShown::totala);
    require_at(leaving, "cancel", 140, 270, 160, 44);
    require_at(leaving, "ok", 320, 270, 160, 44);
    OpenRequest located;
    located.playing = GameShown::totala;
    const Screen located_games = oa::ui::settings::open_games(located);
    OA_CHECK(located_games.controls[0].action == Action::locate);

    OpenRequest both;
    both.both_installed = true;
    for (const char* menu : {"f2menusingleplayer", "f2menuskirmish", "f2menumultiplayer"}) {
        const Screen f2 = oa::ui::settings::open_menu(menu, both);
        const auto* settings = find_control(f2, "settings");
        OA_CHECK(settings != nullptr);
        if (settings != nullptr) {
            OA_CHECK(settings->x == 392);
            OA_CHECK(settings->y == 204);
            OA_CHECK(settings->drawn_width == 24);
            OA_CHECK(settings->width == 44);
            OA_CHECK(settings->height == 44);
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
    touch.controls[1].action = Action::confirm_switch;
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
    OA_CHECK(empty.controls.size() == 2);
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

// At double resolution the panel edge is antialiased. Its fill must
// follow the same 12-point corner as its outline, with no gap between.
void test_switch_corner() {
    namespace kit = oa::ui::kit;
    using namespace oa::ui::settings;
    const auto question = open_switch_box(GameShown::kingdoms);
    oa::ui::frontend_renderer::Surface actual;
    actual.width = 1280;
    actual.height = 960;
    actual.rgb.resize(actual.width * actual.height * 3U);
    auto reference = actual;
    const kit::Canvas canvas{&actual, {0, 0, 2, {}}, nullptr, {}};
    const kit::Canvas expected{&reference, canvas.placement, nullptr, {}};
    draw_screen(question, canvas);
    const kit::Rect bounds{98, 114, 444, 220};
    kit::fill_corner_rect(expected, bounds, 12, kit::colour::panel);
    kit::outline_corner_rect(expected, bounds, 12, kit::colour::accent);
    for (int y = 228; y < 256; ++y) {
        const auto first = (y * actual.width + 196) * 3;
        OA_CHECK(std::memcmp(&actual.rgb[first], &reference.rgb[first], 28 * 3) == 0);
    }
}

void test_pictures() {
    using namespace oa::ui::settings;
    check_picture(
        open_choose_game(), "bd692d4e00500ea41cce2aa210d8a0e99b571ed2828ea452d874e5f14b880d72"
    );
    check_picture(
        open_switch_box(GameShown::kingdoms),
        "23b0a78f21fea1fbb4b96a2a309be6d540053d49173176f2f7766571f31c2094"
    );
    check_picture(
        open_games({.both_installed = true}),
        "ca848bdbce6842461a76f5910794b6d49237be1bbae25ce3e1169e4c3c83f466"
    );
    check_picture(
        open_menu("mainmenu", {.both_installed = true}),
        "ecfd593d513df4564a34c5b198b24f44118b33b064e0ead7f8fab4e9b11bb11a"
    );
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
    SwitchHooks hooks{
        {.both_installed = true, .playing = GameShown::kingdoms}, &switches, [](void* p) {
            ++*static_cast<int*>(p);
        }
    };
    set_switch_hooks(hooks);
    Overlay overlay;
    OA_CHECK(hooks.request.may_switch(GameShown::kingdoms) == SwitchRefusal::already_there);
    OA_CHECK(!request_switch(Action::locate));
    overlay.open_menu("mainmenu");
    OA_CHECK(!overlay.modal());
    int marked = 0;
    overlay.draw(&marked, [](void* count, int x, int y, uint8_t, uint8_t, uint8_t) {
        OA_CHECK(x >= 0 && x < 640 && y >= 0 && y < 480);
        ++*static_cast<int*>(count);
    });
    OA_CHECK(marked > 0);
    OA_CHECK(overlay.screen().focus == -1);
    OA_CHECK(!overlay.key(Key::enter));
    OA_CHECK(overlay.hover(6, 378) && overlay.screen().focus == 0);
    OA_CHECK(!overlay.hover(49, 421));
    OA_CHECK(overlay.hover(50, 420) && overlay.screen().focus == -1);
    OA_CHECK(!overlay.touch(50, 420));
    OA_CHECK(overlay.pad(PadButton::right));
    OA_CHECK(overlay.key(Key::left));
    OA_CHECK(overlay.screen().focus == 0);
    OA_CHECK(overlay.key(Key::right));
    OA_CHECK(overlay.screen().focus == 1);
    OA_CHECK(overlay.pad(PadButton::accept));
    OA_CHECK(overlay.modal());
    OA_CHECK(std::strcmp(overlay.screen().id, "oa_settings__games") == 0);
    OA_CHECK(overlay.touch(360, 210));
    OA_CHECK(std::strcmp(overlay.screen().id, "oa_box_game_switch") == 0);
    OA_CHECK(overlay.pad(PadButton::cancel));
    OA_CHECK(std::strcmp(overlay.screen().id, "oa_settings__games") == 0);
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(!overlay.modal());
    OA_CHECK(overlay.key(Key::left));
    OA_CHECK(overlay.key(Key::enter));
    OA_CHECK(overlay.touch(321, 270));
    OA_CHECK(overlay.switching() && switches == 1);
    overlay.open_menu("mainmenu1");
    OA_CHECK(overlay.touch(6, 378));
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(!overlay.modal() && !overlay.switching() && switches == 1);
    overlay.open_menu("f2menuskirmish");
    OA_CHECK(overlay.touch(392, 204));
    OA_CHECK(overlay.screen().locked);
    OA_CHECK(overlay.touch(361, 212));
    OA_CHECK(!overlay.switching() && switches == 1);
    hooks.request.both_installed = false;
    set_switch_hooks(hooks);
    OA_CHECK(!request_switch(Action::confirm_switch));
    OA_CHECK(hooks.request.may_switch(GameShown::totala) == SwitchRefusal::missing_install);
    set_switch_hooks(hooks);
    overlay.open_menu("mainmenu");
    OA_CHECK(overlay.touch(590, 378));
    OA_CHECK(overlay.key(Key::enter));
    OA_CHECK(overlay.switching() && switches == 2);
    hooks.request.command_line_chose = true;
    set_switch_hooks(hooks);
    OA_CHECK(!request_switch(Action::confirm_switch));
    OA_CHECK(switches == 2);
    set_switch_hooks({});
    OA_CHECK(!request_switch(Action::confirm_switch));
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
    test_games(text);
    test_pictures();
    test_switch_corner();
    test_refusals();
    test_overlay();
    return oa::test::check_exit_status();
}
