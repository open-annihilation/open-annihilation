// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch's screens: 44-point targets, keys, a pad and a touch, the
// tones, and a translation for every label in each language the game ships.
#include "oa/ui/settings/settings.hpp"
#include "oa/ui/settings/profile.hpp"

#include "oa/app/shell/settings_store.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/overlay_pointer.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using oa::ui::game_switch::Action;
using oa::ui::game_switch::GameShown;
using oa::ui::game_switch::OpenRequest;
using oa::ui::game_switch::Screen;
using oa::ui::settings::Key;
using oa::ui::settings::PadButton;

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
        OA_CHECK(control.width >= oa::ui::game_switch::minimum_target);
        OA_CHECK(control.height >= oa::ui::game_switch::minimum_target);
        require_key(text, control.label_key);
        if (control.drawn_width > 0) {
            OA_CHECK(control.drawn_width == 48 || control.drawn_width == 32);
            OA_CHECK(control.drawn_height == control.drawn_width);
        }
    }
}

const oa::ui::game_switch::Control* find_control(const Screen& screen, const char* id) {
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
    oa::ui::kit::set_active_tone_set(oa::ui::kit::ToneSet::neutral);
    const oa::ui::kit::Colour neutral_ink = oa::ui::kit::colour::text;
    const auto menu = oa::ui::game_switch::open_menu("mainmenu", {});
    require_screen(text, menu);
    OA_CHECK(menu.tone == oa::ui::kit::ToneSet::kingdoms);
    OA_CHECK(!(neutral_ink == oa::ui::kit::colour::text));
}

void test_menus(const std::string& text) {
    OpenRequest both;
    both.both_installed = true;
    both.playing = GameShown::kingdoms;
    const Screen menu = oa::ui::game_switch::open_menu("mainmenu", both);
    require_screen(text, menu);
    OA_CHECK(std::strcmp(menu.exit_caption, "Exit to the system") == 0);
    require_at(menu, "game-switch", 12, 420, 48, 48);
    require_at(menu, "library", 520, 12, 48, 48);
    require_at(menu, "settings", 580, 12, 48, 48);
    for (const auto& control : menu.controls)
        OA_CHECK(control.drawn_width == 48 && control.drawn_height == 48);
    Screen touch = menu;
    using oa::ui::settings::press_touch;
    for (int y = 416; y < 420; ++y)
        for (int x = 12; x < 60; ++x)
            OA_CHECK(press_touch(touch, x, y) == Action::none);
    for (int y = 12; y < 60; ++y)
        for (int x = 568; x < 580; ++x)
            OA_CHECK(press_touch(touch, x, y) == Action::none);
    OA_CHECK(press_touch(touch, 12, 420) == Action::confirm_switch);
    OA_CHECK(press_touch(touch, 59, 467) == Action::confirm_switch);
    OA_CHECK(press_touch(touch, 59, 468) == Action::none);
    OA_CHECK(press_touch(touch, 520, 12) == Action::open_library);
    OA_CHECK(press_touch(touch, 567, 59) == Action::open_library);
    OA_CHECK(press_touch(touch, 580, 12) == Action::open_settings);
    OA_CHECK(press_touch(touch, 627, 59) == Action::open_settings);
    OA_CHECK(press_touch(touch, 590, 378) == Action::none);

    const Screen mirror = oa::ui::game_switch::open_menu("oa_ta_main_menu", both);
    require_screen(text, mirror);
    OA_CHECK(mirror.tone == oa::ui::kit::ToneSet::total_annihilation);
    auto mirror_touch = mirror;
    OA_CHECK(press_touch(mirror_touch, 590, 378) == Action::open_library);
    OA_CHECK(press_touch(mirror_touch, 633, 421) == Action::open_library);
    OA_CHECK(press_touch(mirror_touch, 634, 421) == Action::none);
    OA_CHECK(find_control(mirror, "game-switch") != nullptr);
    OA_CHECK(std::strcmp(find_control(mirror, "game-switch")->label_key, "Games") == 0);

    const Screen other = oa::ui::game_switch::open_menu("mainmenu1", both);
    require_screen(text, other);
    OA_CHECK(find_control(other, "game-switch") != nullptr);

    OpenRequest one = both;
    one.both_installed = false;
    const Screen alone = oa::ui::game_switch::open_menu("mainmenu", one);
    require_screen(text, alone);
    OA_CHECK(find_control(alone, "game-switch") == nullptr);
    OA_CHECK(find_control(alone, "library") != nullptr);

    OpenRequest match = both;
    match.during_match = true;
    const Screen f2 = oa::ui::game_switch::open_menu("f2menusingleplayer", match);
    require_screen(text, f2);
    const auto* f2_settings = find_control(f2, "settings");
    OA_CHECK(find_control(f2, "game-switch") == nullptr);
    OA_CHECK(f2_settings != nullptr && f2_settings->drawn_width == 48);
    require_at(f2, "settings", 70, 188, 48, 48);
    Screen f2_touch = f2;
    OA_CHECK(oa::ui::settings::press_touch(f2_touch, 71, 189) == Action::open_settings);
    // Nothing is left beside Resume.
    OA_CHECK(oa::ui::settings::press_touch(f2_touch, 414, 226) == Action::none);
    require_screen(text, oa::ui::game_switch::open_menu("f2menuskirmish", match));
    require_screen(text, oa::ui::game_switch::open_menu("f2menumultiplayer", match));
    require_screen(text, oa::ui::game_switch::open_menu("oa_f2menu_replay", match));
    const Screen hidden = oa::ui::game_switch::open_menu("mainmenu", match);
    OA_CHECK(find_control(hidden, "game-switch") == nullptr);
}

void test_targets() {
    OpenRequest both;
    both.both_installed = true;
    for (const char* menu :
         {"f2menusingleplayer", "f2menuskirmish", "f2menumultiplayer", "oa_f2menu_replay"}) {
        const Screen f2 = oa::ui::game_switch::open_menu(menu, both);
        const auto* settings_button = find_control(f2, "settings");
        OA_CHECK(settings_button != nullptr);
        if (settings_button != nullptr) {
            OA_CHECK(settings_button->x == 70);
            OA_CHECK(settings_button->y == 188);
            OA_CHECK(settings_button->drawn_width == 48);
            OA_CHECK(settings_button->width == 48);
            OA_CHECK(settings_button->height == 48);
        }
    }

    Screen keys = oa::ui::game_switch::open_menu("mainmenu", both);
    OA_CHECK(keys.control_count == 3);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::right) == Action::none);
    OA_CHECK(keys.focus == 1);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::left) == Action::none);
    OA_CHECK(keys.focus == 0);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::up) == Action::none);
    OA_CHECK(keys.focus == 2);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::enter) == Action::open_settings);
    OA_CHECK(oa::ui::settings::press_key(keys, Key::escape) == Action::cancel);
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

    Screen pad_step = oa::ui::game_switch::open_menu("mainmenu", both);
    pad_step.focus = 1;
    OA_CHECK(oa::ui::settings::press_pad(pad_step, PadButton::up) == Action::none);
    OA_CHECK(pad_step.focus == 0);
    OA_CHECK(oa::ui::settings::press_pad(pad_step, PadButton::cancel) == Action::cancel);
}

/// A picture that is one colour, clear in its top left corner, as the shipped
/// icons are clear in theirs.
struct TestIcons {
    static constexpr uint32_t side = 48;
    std::vector<uint8_t> library = one_colour(200, 40, 30);
    std::vector<uint8_t> settings = one_colour(30, 60, 210);

    static std::vector<uint8_t> one_colour(uint8_t red, uint8_t green, uint8_t blue) {
        std::vector<uint8_t> pixels;
        for (uint32_t at = 0; at < side * side; ++at)
            pixels.insert(pixels.end(), {red, green, blue, uint8_t{255}});
        for (uint32_t y = 0; y < 8; ++y)
            for (uint32_t x = 0; x < 8; ++x)
                pixels[(y * side + x) * 4 + 3] = 0;
        return pixels;
    }

    oa::ui::frontend_renderer::RgbaPicture picture(bool of_library) const {
        return {side, side, of_library ? library : settings};
    }

    oa::ui::settings::MarkIcons hooks() {
        return {this, [](void* context, bool of_library, int32_t drawn) {
                    OA_CHECK(drawn == 48 || drawn == 32);
                    return static_cast<TestIcons*>(context)->picture(of_library);
                }};
    }
};

/// Every menu draws the shared menu icon button, on both games' main menus
/// and on the pause menus, with the state and the count it is in.
void test_pictures() {
    namespace kit = oa::ui::kit;
    using namespace oa::ui::game_switch;
    using namespace oa::ui::settings;
    TestIcons icons;
    // The same fixed glyphs on every machine, with or without a game's fonts.
    oa::ui::frontend_renderer::TextFont font;
    font.font.nominal_height = 8;
    font.ink[1] = static_cast<uint16_t>(oa::ui::frontend_renderer::blend_opaque);
    for (auto& glyph : font.font.glyphs)
        glyph = oa::formats::fnt::Glyph{
            4, 8, 0, 0, std::vector<uint8_t>(32, 1), std::vector<uint8_t>(32, 1)
        };
    const kit::Fonts fonts{font, font, {}, {}};
    const auto check = [&](const char* name, int focus, bool held) {
        Screen menu = open_menu(name, {.both_installed = true});
        menu.focus = focus;
        menu.mark_held = held;
        menu.library_mark = {.corner = kit::OaButtonCorner::count, .count = 7};
        oa::ui::frontend_renderer::Surface drawn;
        drawn.width = 640;
        drawn.height = 480;
        drawn.rgb.resize(640 * 480 * 3, 90);
        auto expected = drawn;
        draw_screen(menu, {&drawn, {0, 0, 1, {}}, &fonts, {}}, icons.hooks());
        for (int index = 0; index < menu.control_count; ++index) {
            const auto& control = menu.controls[index];
            const int side = control.drawn_width;
            const kit::Point at{
                control.x + (control.width - side) / 2, control.y + (control.height - side) / 2
            };
            kit::Canvas canvas =
                kit::placed_at(kit::Canvas{&expected, {0, 0, 1, {}}, &fonts, {}}, at);
            const auto state = index != focus ? kit::OaButtonState::idle
                               : held         ? kit::OaButtonState::pressed
                                              : kit::OaButtonState::hovered;
            const std::string_view id(control.id);
            if (id == "game-switch") {
                draw_game_switch(
                    canvas,
                    {0, 0, side, side},
                    state,
                    std::string_view(name) == "oa_ta_main_menu" ? "TA:K" : "TA"
                );
                continue;
            }
            const bool library = id == "library";
            canvas.icon = icons.picture(library);
            kit::draw_menu_icon_button(
                canvas, side, state, false, library ? menu.library_mark : kit::OaButtonMark{}
            );
        }
        if (drawn.rgb != expected.rgb)
            std::fprintf(stderr, "%s focus %d held %d is drawn otherwise\n", name, focus, held);
        OA_CHECK(drawn.rgb == expected.rgb);
        OA_CHECK(std::ranges::any_of(drawn.rgb, [](uint8_t level) { return level != 90; }));
    };
    for (const char* name : {"mainmenu", "mainmenu1", "oa_ta_main_menu"})
        for (int focus = -1; focus < 3; ++focus)
            check(name, focus, false);
    for (const char* name :
         {"f2menusingleplayer", "f2menuskirmish", "f2menumultiplayer", "oa_f2menu_replay"}) {
        check(name, -1, false);
        check(name, 0, false);
        check(name, 0, true);
    }
}

/// The overlay hands the host each mark's own alpha, so a clear corner leaves
/// the menu there, and draws a mark a large battle moved past the menus' size.
void test_overlay_marks() {
    using namespace oa::ui::game_switch;
    using namespace oa::ui::settings;

    struct Seen {
        int left{10000}, top{10000}, right{}, bottom{};
        bool corner{}, clear{};
    };

    const auto look = [](const Overlay& overlay) {
        Seen seen;
        overlay.draw(
            &seen, [](void* context, int x, int y, uint8_t, uint8_t, uint8_t, uint8_t alpha) {
                auto& in = *static_cast<Seen*>(context);
                in.clear = in.clear || alpha == 0;
                in.left = std::min(in.left, x);
                in.top = std::min(in.top, y);
                in.right = std::max(in.right, x);
                in.bottom = std::max(in.bottom, y);
                in.corner = in.corner || (x == 370 && y == 488);
            }
        );
        return seen;
    };
    TestIcons icons;
    Overlay overlay;
    overlay.icons = icons.hooks();
    overlay.open_menu("f2menuskirmish", {1280, 960}, {300, 300});
    const Seen moved = look(overlay);
    OA_CHECK(moved.right == 370 + 47 && moved.bottom == 488 + 47);
    OA_CHECK(!moved.corner && !moved.clear);
}

/// The Library button counts the packages the player added, and counts them
/// again as the Library closes.
void test_package_count() {
    using namespace oa::ui::game_switch;
    using namespace oa::ui::settings;

    struct Shelf {
        int packages{1};
    } shelf;

    SwitchHooks hooks;
    hooks.request.playing = GameShown::kingdoms;
    hooks.context = &shelf;
    Overlay overlay;
    set_switch_hooks(hooks);
    overlay.open_menu("mainmenu");
    OA_CHECK(overlay.screen().library_mark.corner == oa::ui::kit::OaButtonCorner::none);
    hooks.read_packages = [](void* context, oa::ui::library::Inputs& inputs) {
        inputs.installed.clear();
        for (int at = 0; at < static_cast<Shelf*>(context)->packages; ++at) {
            oa::ui::library::Installed mod;
            mod.kind = oa::ui::library::Kind::mod;
            mod.key = "mod" + std::to_string(at);
            mod.supported_games = {"kingdoms"};
            inputs.installed.push_back(mod);
        }
    };
    set_switch_hooks(hooks);
    overlay.open_menu("mainmenu");
    OA_CHECK(overlay.screen().library_mark.corner == oa::ui::kit::OaButtonCorner::count);
    OA_CHECK(overlay.screen().library_mark.count == 1);
    shelf.packages = 3;
    OA_CHECK(overlay.touch(544, 36));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_library");
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(!overlay.modal() && overlay.screen().library_mark.count == 3);
    overlay.open_menu("f2menuskirmish");
    OA_CHECK(overlay.screen().library_mark.corner == oa::ui::kit::OaButtonCorner::none);
    set_switch_hooks({});
}

void test_refusals() {
    using namespace oa::ui::game_switch;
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
    using namespace oa::ui::game_switch;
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
    overlay.draw(&marked, [](void* count, int x, int y, uint8_t, uint8_t, uint8_t, uint8_t) {
        OA_CHECK(x >= 0 && x < 640 && y >= 0 && y < 480);
        ++*static_cast<int*>(count);
    });
    OA_CHECK(marked > 0);
    OA_CHECK(overlay.screen().focus == -1);
    OA_CHECK(!overlay.key(Key::enter));
    OA_CHECK(overlay.hover(12, 420) && overlay.screen().focus == 0);
    OA_CHECK(!overlay.hover(59, 467));
    OA_CHECK(overlay.hover(60, 467) && overlay.screen().focus == -1);
    OA_CHECK(!overlay.touch(60, 467));
    OA_CHECK(!overlay.touch(12, 419));
    OA_CHECK(!overlay.touch(11, 420));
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
        OA_CHECK(overlay.touch(12, 420));
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_confirm_switch");
        OA_CHECK(overlay.key(Key::enter) && !overlay.switching());
        OA_CHECK(!overlay.modal() && overlay.screen().focus == 0);
        OA_CHECK(overlay.touch(59, 467));
        OA_CHECK(overlay.key(Key::escape) && !overlay.switching());
    }
    OA_CHECK(switches == 0);
    OA_CHECK(overlay.pad(PadButton::accept));
    OA_CHECK(overlay.key(Key::right));
    OA_CHECK(overlay.key(Key::enter) && overlay.switching() && switches == 1);
    overlay.open_menu("f2menuskirmish", {640, 480}, {-20, 66});
    const auto& shifted = overlay.screen();
    OA_CHECK(shifted.control_count == 1);
    OA_CHECK(shifted.controls[0].x == 50 && shifted.controls[0].y == 254);
    OA_CHECK(shifted.controls[1].x == 0 && shifted.controls[1].y == 0);
    overlay.open_menu("f2menuskirmish");
    OA_CHECK(overlay.handle(Action::open_settings));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(std::string_view(overlay.screen().id) == "f2menuskirmish");
    OA_CHECK(overlay.touch(70, 188));
    OA_CHECK(!overlay.modal());
    OA_CHECK(overlay.release(70, 188));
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
    OA_CHECK(overlay.touch(627, 59));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
    OA_CHECK(overlay.key(Key::escape));
    OA_CHECK(overlay.touch(520, 12));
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

const oa::ui::kit::Control* named_control(const oa::ui::kit::DisplayList& list, const char* name) {
    for (const oa::ui::kit::Control& control : list.controls)
        if (control.name == name)
            return &control;
    return nullptr;
}

void write_controls(const oa::ui::kit::DisplayList& list) {
    for (const oa::ui::kit::Control& control : list.controls) {
        std::fprintf(
            stderr,
            "control %s at %d,%d %dx%d enabled %d\n",
            control.name.c_str(),
            static_cast<int>(control.rect.x),
            static_cast<int>(control.rect.y),
            static_cast<int>(control.rect.width),
            static_cast<int>(control.rect.height),
            control.enabled ? 1 : 0
        );
    }
}

oa::ui::kit::Rect reachable_rect(const oa::ui::kit::Control& control) {
    const oa::ui::kit::Rect& rect = control.rect;
    if (control.clip.width <= 0 || control.clip.height <= 0)
        return rect;
    const int32_t left = rect.x > control.clip.x ? rect.x : control.clip.x;
    const int32_t top = rect.y > control.clip.y ? rect.y : control.clip.y;
    const int32_t rect_right = rect.x + rect.width;
    const int32_t clip_right = control.clip.x + control.clip.width;
    const int32_t rect_bottom = rect.y + rect.height;
    const int32_t clip_bottom = control.clip.y + control.clip.height;
    const int32_t right = rect_right < clip_right ? rect_right : clip_right;
    const int32_t bottom = rect_bottom < clip_bottom ? rect_bottom : clip_bottom;
    return {left, top, right > left ? right - left : 0, bottom > top ? bottom - top : 0};
}

bool press_named(oa::ui::settings::Overlay& overlay, const char* name) {
    const oa::ui::kit::Control* control = named_control(overlay.controls(), name);
    if (control == nullptr || !control->enabled) {
        std::fprintf(stderr, "missing %s\n", name);
        write_controls(overlay.controls());
        return false;
    }
    const oa::ui::kit::Rect hit = reachable_rect(*control);
    if (hit.width <= 0 || hit.height <= 0) {
        std::fprintf(stderr, "clipped %s\n", name);
        write_controls(overlay.controls());
        return false;
    }
    const auto frame = oa::ui::kit::frame_of({overlay.viewport().x, overlay.viewport().y});
    const auto size = oa::ui::library::window_size(frame);
    const int x = (overlay.viewport().x - size.x) / 2 + hit.x + hit.width / 2;
    const int y = (overlay.viewport().y - size.y) / 2 + hit.y + hit.height / 2;
    overlay.touch(x, y);
    overlay.release(x, y);
    return true;
}

std::string screen_words(const oa::ui::kit::DisplayList& list) {
    std::string words;
    const auto add = [&](const std::string& part) {
        if (part.empty())
            return;
        if (!words.empty())
            words.push_back(' ');
        words += part;
    };
    for (const oa::ui::kit::Control& control : list.controls) {
        add(control.text);
        add(control.label);
    }
    for (const oa::ui::kit::Item& item : list.items) {
        add(item.text);
        for (const std::string& line : item.lines)
            add(line);
    }
    return words;
}

struct LibraryProbe {
    int reads{};
    bool playing{};
    bool refuse{};
    int calls{};
    oa::ui::library::Action action{oa::ui::library::Action::play_now};
    std::string folder{"Mods/ridge"};
};

void read_one_mod(void* context, oa::ui::library::Inputs& inputs) {
    auto& probe = *static_cast<LibraryProbe*>(context);
    ++probe.reads;
    inputs.games.only_section = true;
    oa::ui::library::Installed mod;
    mod.kind = oa::ui::library::Kind::mod;
    mod.key = "ridge";
    mod.name = "Ridge";
    mod.folder = probe.folder;
    mod.supported_games = {"kingdoms"};
    mod.playing = probe.playing;
    inputs.installed.clear();
    inputs.installed.push_back(std::move(mod));
}

oa::ui::game_switch::PackageActionResult act_on_one(
    void* context,
    oa::ui::library::Action action,
    const oa::ui::library::Library&,
    const oa::ui::library::EntryId&
) {
    auto& probe = *static_cast<LibraryProbe*>(context);
    ++probe.calls;
    probe.action = action;
    oa::ui::game_switch::PackageActionResult result;
    if (probe.refuse) {
        result.problem = oa::ui::library::UninstallProblem::outside;
        return result;
    }
    result.reload = true;
    return result;
}

oa::ui::game_switch::SwitchHooks probe_hooks(LibraryProbe& probe) {
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.request.playing = GameShown::kingdoms;
    hooks.context = &probe;
    hooks.read_packages = read_one_mod;
    hooks.act_on_package = act_on_one;
    return hooks;
}

void open_ridge_details(oa::ui::settings::Overlay& overlay) {
    overlay.open_menu("mainmenu");
    OA_CHECK(overlay.handle(Action::open_library));
    OA_CHECK(press_named(overlay, "library.tab.mods"));
    OA_CHECK(press_named(overlay, "library.row.ridge"));
}

/// Clears an environment variable.
///
/// @param name the variable
void clear_environment(const char* name) {
#ifdef _WIN32
    (void)_putenv_s(name, "");
#else
    (void)unsetenv(name);
#endif
}

/// The menu reads the packages for its count, and opening the Library reads
/// them again. Play now asks the hook and reads again.
/// With no hooks the package tabs stay hidden, and a shipped run prints no Library lines.
void test_library_hooks() {
    using namespace oa::ui::game_switch;
    using namespace oa::ui::settings;
    clear_environment("OA_NOTE_LIBRARY");
    LibraryProbe probe;
    set_switch_hooks(probe_hooks(probe));
    Overlay overlay;
    overlay.open_menu("mainmenu");
    std::ostringstream captured;
    std::streambuf* previous = std::cout.rdbuf(captured.rdbuf());
    const bool opened = overlay.handle(Action::open_library);
    std::cout.rdbuf(previous);
    OA_CHECK(opened);
    OA_CHECK(probe.reads == 2);
    OA_CHECK(captured.str().find("Library mods") == std::string::npos);
    OA_CHECK(captured.str().find("Library library.tab") == std::string::npos);
    OA_CHECK(named_control(overlay.controls(), "library.tab.mods") != nullptr);
    OA_CHECK(press_named(overlay, "library.tab.mods"));
    OA_CHECK(press_named(overlay, "library.row.ridge"));
    OA_CHECK(press_named(overlay, "library.action.play-now"));
    OA_CHECK(probe.calls == 1);
    OA_CHECK(probe.action == oa::ui::library::Action::play_now);
    OA_CHECK(probe.reads == 3);

    set_switch_hooks({});
    Overlay games_only;
    games_only.open_menu("mainmenu");
    OA_CHECK(games_only.handle(Action::open_library));
    OA_CHECK(named_control(games_only.controls(), "library.tab.mods") == nullptr);
    OA_CHECK(named_control(games_only.controls(), "library.tab.games") != nullptr);
    set_switch_hooks({});
}

/// Uninstall asks first, and Cancel leaves the package in place. A mod being
/// played shows a notice, and confirming that notice does not uninstall it.
/// A removal that moves nothing says why. A folder with no parent is named
/// on its own. The hook runs only for Uninstall.
void test_library_uninstall() {
    using namespace oa::ui::game_switch;
    using namespace oa::ui::settings;
    LibraryProbe playing;
    playing.playing = true;
    set_switch_hooks(probe_hooks(playing));
    Overlay live;
    open_ridge_details(live);
    OA_CHECK(press_named(live, "library.action.uninstall"));
    OA_CHECK(playing.calls == 0);
    const std::string refused = screen_words(live.controls());
    OA_CHECK(refused.find("Switch it off first") != std::string::npos);
    OA_CHECK(named_control(live.controls(), "prompt.ok") != nullptr);
    OA_CHECK(named_control(live.controls(), "prompt.uninstall") == nullptr);
    OA_CHECK(live.key(Key::yes));
    OA_CHECK(playing.calls == 0);

    LibraryProbe idle;
    idle.refuse = true;
    set_switch_hooks(probe_hooks(idle));
    Overlay asked;
    open_ridge_details(asked);
    OA_CHECK(press_named(asked, "library.action.uninstall"));
    OA_CHECK(idle.calls == 0);
    OA_CHECK(named_control(asked.controls(), "prompt.uninstall") != nullptr);
    const std::string question = screen_words(asked.controls());
    OA_CHECK(question.find("Its folder, Mods/ridge,") != std::string::npos);
    OA_CHECK(asked.key(Key::yes));
    OA_CHECK(idle.calls == 1);
    OA_CHECK(idle.action == oa::ui::library::Action::uninstall);
    const std::string failed = screen_words(asked.controls());
    OA_CHECK(failed.find("was not uninstalled") != std::string::npos);
    OA_CHECK(named_control(asked.controls(), "prompt.ok") != nullptr);

    LibraryProbe cancelled;
    set_switch_hooks(probe_hooks(cancelled));
    Overlay cancel;
    open_ridge_details(cancel);
    OA_CHECK(press_named(cancel, "library.action.uninstall"));
    OA_CHECK(cancelled.calls == 0);
    OA_CHECK(cancel.key(Key::escape));
    OA_CHECK(cancelled.calls == 0);
    OA_CHECK(named_control(cancel.controls(), "library.action.uninstall") != nullptr);

    LibraryProbe bare;
    bare.folder = "ridge";
    set_switch_hooks(probe_hooks(bare));
    Overlay named;
    open_ridge_details(named);
    OA_CHECK(press_named(named, "library.action.uninstall"));
    const std::string label = screen_words(named.controls());
    OA_CHECK(label.find("Its folder, ridge,") != std::string::npos);
    OA_CHECK(label.find("/ridge") == std::string::npos);
    set_switch_hooks({});
}

/// A profile of an earlier version, which kept Kingdoms' settings apart, is
/// read by both games after one start.
void test_old_settings_move_once() {
    namespace engine = oa::ui::engine_settings;
    namespace stored = engine::key;
    using oa::platform::preferences::Values;
    const auto name = [](std::string_view key) { return std::string(key); };
    const Values old{
        {"kingdoms.controls.escape", "1"},
        {"kingdoms.graphics.density", "0"},
        {"kingdoms.graphics.frame", "0"},
        {"kingdoms.graphics.frames", "75"},
        {"kingdoms.graphics.scaling", "whole"},
        {"kingdoms.graphics.screen", "desktop"},
        {"kingdoms.graphics.sync", "1"},
        {"kingdoms.mods.row", "none"},
        {"open-annihilation.kingdoms.mod-directory", "/mods/lion"},
        {"open-annihilation.kingdoms.settings.keys.show-on-buttons", "1"},
        {"open-annihilation.kingdoms.settings.renderer", "hardware-2d"},
        {"open-annihilation.kingdoms.settings.touch-left-handed", "1"},
        {"open-annihilation.kingdoms.settings.unit-limit", "500"},
        {"open-annihilation.mod-directory", "/mods/arm"},
        {"open-annihilation.unit-limit", "1000"},
        {"untouched", "kept"},
    };
    Values profile = old;
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(profile));
    const Values moved{
        {name(stored::escape_opens_menu), "1"},
        {name(stored::native_density), "0"},
        {name(stored::window_frame), "hidden-in-play"},
        {name(stored::max_frame_rate), "75"},
        {name(stored::menu_scaling), "whole-steps"},
        {name(stored::screen_size), "desktop"},
        {name(stored::vertical_sync), "1"},
        {"open-annihilation.kingdoms.mod-directory", "/mods/lion"},
        {name(stored::keys_show_on_buttons), "1"},
        {name(stored::renderer), "hardware-2d"},
        {name(stored::touch_left_handed), "1"},
        {name(stored::mod_directory), "/mods/arm"},
        {name(stored::unit_limit), "1000"},
        {"untouched", "kept"},
    };
    OA_CHECK(profile == moved);
    // The other scalings have the same word under both keys.
    Values unfiltered{{"kingdoms.graphics.scaling", "unfiltered"}};
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(unfiltered));
    OA_CHECK((unfiltered == Values{{name(stored::menu_scaling), "unfiltered"}}));
    // The second start has nothing to do.
    OA_CHECK(!oa::ui::settings::move_old_kingdoms_settings(profile));
    OA_CHECK(profile == moved);

    // Both games read the same values, the unit limit among them.
    const auto kingdoms = oa::ui::settings::read_kingdoms_settings(profile, {}).current;
    const auto totala = engine::read_settings(profile, {}, false);
    for (const auto& settings : {kingdoms, totala}) {
        OA_CHECK(settings.escape_opens_menu && settings.vertical_sync);
        OA_CHECK(!settings.native_density && settings.touch_left_handed);
        OA_CHECK(settings.max_frame_rate == 75);
        OA_CHECK(settings.menu_scaling == engine::MenuScaling::whole_steps);
        OA_CHECK(settings.renderer == totala.renderer);
    }
    OA_CHECK(kingdoms.unit_limit == 1000 && totala.unit_limit == 1000);

    // The limit Kingdoms kept for itself becomes the shared one only while there is none.
    Values own{{"open-annihilation.kingdoms.unit-limit", "700"}};
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(own));
    OA_CHECK((own == Values{{name(stored::unit_limit), "700"}}));
    OA_CHECK(!oa::ui::settings::move_old_kingdoms_settings(own));
    Values both{
        {name(stored::unit_limit), "300"}, {"open-annihilation.kingdoms.unit-limit", "700"}
    };
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(both));
    OA_CHECK((both == Values{{name(stored::unit_limit), "300"}}));

    // A choice the games already share stays. The renderer is one choice
    // stored under either of two keys.
    Values shared{
        {name(stored::hardware_acceleration), "0"},
        {name(stored::vertical_sync), "0"},
        {"kingdoms.graphics.screen", "window"},
        {"kingdoms.graphics.sync", "1"},
        {"open-annihilation.kingdoms.settings.renderer", "full-3d"},
        {"open-annihilation.kingdoms.settings.touch-left-handed", "1"},
    };
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(shared));
    OA_CHECK(
        (shared == Values{
                       {name(stored::hardware_acceleration), "0"},
                       {name(stored::touch_left_handed), "1"},
                       {name(stored::vertical_sync), "0"},
                   })
    );
}

/// What Kingdoms writes is what Total Annihilation reads, the unit limit
/// among it, and each keeps its own search limit.
void test_kingdoms_writes_the_shared_keys() {
    namespace engine = oa::ui::engine_settings;
    using oa::platform::preferences::Values;
    Values profile{
        {std::string(engine::key::mod_directory), "/mods/arm"},
        {std::string(engine::key::picked_mod_directory), "/mods/core"},
        {std::string(engine::key::unit_limit), "1000"},
        {"untouched", "kept"},
    };
    const auto opened = oa::ui::settings::read_kingdoms_settings(profile, {});
    auto chosen = opened.current;
    chosen.language = "fr";
    chosen.touch_left_handed = true;
    chosen.pad_left_handed = true;
    chosen.unit_limit = 500;
    chosen.path_search_nodes = 4000;
    oa::ui::settings::write_kingdoms_settings(profile, opened, chosen, false);
    OA_CHECK(
        (profile == Values{
                        {std::string(engine::key::language), "fr"},
                        {std::string(engine::key::mod_directory), "/mods/arm"},
                        {std::string(engine::key::pad_left_handed), "1"},
                        {std::string(engine::key::picked_mod_directory), "/mods/core"},
                        {std::string(engine::key::touch_left_handed), "1"},
                        {std::string(engine::key::unit_limit), "500"},
                        {"open-annihilation.kingdoms.path-search-nodes", "4000"},
                        {"untouched", "kept"},
                    })
    );
    const auto totala = engine::read_settings(profile, {}, false);
    OA_CHECK(totala.language == "fr" && totala.touch_left_handed && totala.pad_left_handed);
    OA_CHECK(totala.unit_limit == 500);
    OA_CHECK(totala.path_search_nodes != 4000);

    // Restore defaults takes the shared limit and Kingdoms' own search limit away.
    const auto again = oa::ui::settings::read_kingdoms_settings(profile, {});
    OA_CHECK(again.current.mod_folder.empty() && again.current.picked_mod_folder.empty());
    OA_CHECK(again.defaults == engine::default_settings({}));
    oa::ui::settings::write_kingdoms_settings(profile, again, again.defaults, true);
    OA_CHECK(!profile.contains("open-annihilation.kingdoms.path-search-nodes"));
    OA_CHECK(!profile.contains(std::string(engine::key::unit_limit)));
    OA_CHECK(profile.at(std::string(engine::key::mod_directory)) == "/mods/arm");
    OA_CHECK(profile.at(std::string(engine::key::picked_mod_directory)) == "/mods/core");

    // Either key is a choice of renderer.
    const auto renderer = [](const Values& values) {
        return oa::ui::settings::read_kingdoms_settings(values, {}).renderer;
    };
    OA_CHECK(!renderer(profile));
    OA_CHECK(
        renderer({{std::string(engine::key::renderer), "software"}}) == engine::Renderer::software
    );
    OA_CHECK(
        renderer({{std::string(engine::key::hardware_acceleration), "0"}}) ==
        engine::Renderer::software
    );
}

/// The running game reads the shared unit limit with the limits it gives itself.
void test_the_game_reads_the_unit_limit() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    using oa::app::shell::current_settings;
    const engine::Inputs game{
        .units_per_player = {.default_limit = 900, .minimum = 30, .maximum = 900}
    };
    oa::ui::game_switch::set_switch_hooks({});
    OA_CHECK(current_settings(game).unit_limit == 900);
    OA_CHECK(current_settings({}).unit_limit == engine::default_unit_limit);

    // The player's file, in a run without the shell's settings.
    const auto file = oa::test::make_scratch_directory("settings-units") / "preferences.conf";
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.request.profile = &file;
    const auto stored = [&](const char* text) {
        prefs::save(file, {{std::string(engine::key::unit_limit), text}});
        oa::ui::game_switch::set_switch_hooks(hooks);
        return current_settings(game).unit_limit;
    };
    OA_CHECK(stored("500") == 500);
    OA_CHECK(stored("31") == 31);
    OA_CHECK(stored("5") == 30);
    OA_CHECK(stored("1500") == 1500);
    OA_CHECK(stored("9000") == engine::highest_unit_limit);

    // The shell's settings come before the file.
    auto shell = oa::ui::settings::read_kingdoms_settings({}, game);
    shell.current.unit_limit = 800;
    hooks.settings = &shell;
    oa::ui::game_switch::set_switch_hooks(hooks);
    OA_CHECK(current_settings(game).unit_limit == 800);
    oa::ui::game_switch::set_switch_hooks({});
}

/// OK keeps what another writer stored since, writes the game's own options
/// only when one of them changed, and tells of another renderer.
void test_accepted_settings_are_saved() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    using oa::ui::settings::accept_kingdoms_settings;
    const auto file = oa::test::make_scratch_directory("settings-accept") / "preferences.conf";
    const std::string language(engine::key::language);
    const std::string sound("sound");
    const oa::ui::settings::GameOptions game{
        .write = [](prefs::Values& values, const engine::EngineSettings&) {
            values["sound"] = "written";
        }
    };
    auto stored = oa::ui::settings::read_kingdoms_settings({}, {});
    prefs::save(file, {{"untouched", "kept"}});
    auto chosen = stored.current;
    chosen.language = "fr";
    OA_CHECK(!accept_kingdoms_settings(file, stored, chosen, false, game));
    OA_CHECK(stored.current == chosen);
    OA_CHECK((prefs::load(file) == prefs::Values{{language, "fr"}, {"untouched", "kept"}}));

    const auto saved_sound = [&](const engine::EngineSettings& next, bool restored) {
        auto values = prefs::load(file);
        values.erase(sound);
        prefs::save(file, values);
        OA_CHECK(!accept_kingdoms_settings(file, stored, next, restored, game));
        return prefs::load(file).contains(sound);
    };
    OA_CHECK(!saved_sound(chosen, false));
    OA_CHECK(saved_sound(chosen, true));
    chosen.effects_volume = chosen.effects_volume == 0 ? 1 : 0;
    OA_CHECK(saved_sound(chosen, false));
    chosen.music_volume = chosen.music_volume == 0 ? 1 : 0;
    OA_CHECK(saved_sound(chosen, false));
    chosen.music_enabled = !chosen.music_enabled;
    OA_CHECK(saved_sound(chosen, false));
    chosen.unit_speech = !chosen.unit_speech;
    OA_CHECK(saved_sound(chosen, false));
    chosen.left_click_orders = !chosen.left_click_orders;
    OA_CHECK(saved_sound(chosen, false));
    chosen.hardware_cursor = !chosen.hardware_cursor;
    OA_CHECK(saved_sound(chosen, false));
    // The other game's cursor stays as the player set it there.
    OA_CHECK(!prefs::load(file).contains(std::string(engine::key::hardware_cursor)));
    OA_CHECK(!saved_sound(chosen, false));

    // Without a profile the change lasts as long as the game runs.
    const auto before = prefs::load(file);
    chosen.set_renderer(
        chosen.renderer == engine::Renderer::software ? engine::Renderer::full_3d
                                                      : engine::Renderer::software
    );
    OA_CHECK(accept_kingdoms_settings({}, stored, chosen, false, game));
    OA_CHECK(stored.current == chosen && prefs::load(file) == before);
}

/// The menus and a battle's own menu open the same dialog: the same sections
/// with the same rows at the same places.
void test_every_menu_opens_one_dialog() {
    using oa::ui::settings::Overlay;
    const auto settings = oa::ui::settings::read_kingdoms_settings({}, {});
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.settings = &settings;
    hooks.game_controls = true;
    hooks.request.playing = GameShown::kingdoms;
    hooks.request.both_installed = true;
    oa::ui::game_switch::set_switch_hooks(hooks);
    const auto shown = [](const char* menu) {
        Overlay overlay;
        overlay.devices = {.touch = true, .pad = true};
        overlay.open_menu(menu);
        OA_CHECK(overlay.open_settings());
        std::vector<std::string> sections;
        for (const auto& control : overlay.controls().controls)
            if (control.name.starts_with("settings.nav."))
                sections.push_back(control.name);
        std::vector<std::string> lines;
        const oa::test::OverlayPointer pointer{overlay};
        for (const auto& section : sections) {
            OA_CHECK(pointer.press(section));
            lines.push_back("== " + section);
            // The links that leave the game are the one thing a battle locks.
            if (section == "settings.nav.games")
                continue;
            for (const auto& control : overlay.controls().controls)
                lines.push_back(
                    control.name + "=" + control.text + " " + std::to_string(control.rect.x) + "," +
                    std::to_string(control.rect.y)
                );
        }
        return lines;
    };
    const auto menu = shown("mainmenu1");
    for (const char* section :
         {"== settings.nav.controls",
          "== settings.nav.touch",
          "== settings.nav.controller",
          "== settings.nav.graphics",
          "== settings.nav.language",
          "== settings.nav.games",
          "== settings.nav.mods",
          "== settings.nav.common"})
        OA_CHECK(std::ranges::count(menu, section) == 1);
    for (const char* other : {"mainmenu", "f2menuskirmish", "f2menusingleplayer"})
        OA_CHECK(shown(other) == menu);
    oa::ui::game_switch::set_switch_hooks({});
}

/// The Screen size slider opens at the window's own size. Moving it gives the
/// host a size to apply, even one that is stored already, and an untouched
/// slider gives none.
void test_screen_size_is_a_choice() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    const auto profile = oa::test::make_scratch_directory("settings-size") / "preferences.conf";
    const std::string key(engine::key::screen_size);
    prefs::save(profile, {{"untouched", "kept"}});
    oa::ui::game_switch::set_switch_hooks(oa::test::storing_shell(profile));
    oa::ui::settings::Overlay overlay;
    const std::vector<engine::ScreenSize> offered{{640, 480}, {800, 600}, {1024, 768}};
    overlay.window = {offered, {{640, 480}}};
    overlay.open_menu("mainmenu1");
    const oa::test::OverlayPointer pointer{overlay};
    const auto shown = [&] {
        const auto size = oa::test::overlay_control(overlay, "settings.screen-size");
        return size ? size->text : std::string{};
    };
    const auto open = [&] {
        OA_CHECK(overlay.open_settings());
        OA_CHECK(pointer.press("settings.nav.graphics"));
    };
    // Moves the knob to an end of the slider, then some stops back.
    const auto move = [&](Key end, int back) {
        // A click moves the keyboard's focus once a key has shown it.
        (void)overlay.key(Key::tab);
        OA_CHECK(pointer.press("settings.screen-size"));
        for (int step = 0; step < 8; ++step)
            (void)overlay.key(end);
        for (int step = 0; step < back; ++step)
            (void)overlay.key(end == Key::left ? Key::right : Key::left);
    };

    open();
    OA_CHECK(shown() == "640 x 480");
    OA_CHECK(pointer.press("settings.ok"));
    OA_CHECK(!overlay.take_screen_size() && !prefs::load(profile).contains(key));

    open();
    move(Key::right, 0);
    OA_CHECK(shown() == "1024 x 768");
    OA_CHECK(pointer.press("settings.ok"));
    OA_CHECK((overlay.take_screen_size() == engine::ScreenSize{1024, 768}));
    OA_CHECK(!overlay.take_screen_size());
    OA_CHECK(prefs::load(profile)[key] == "1024x768");

    // A window sized by hand reads Custom, and the size stored is a choice.
    overlay.window.size = {900, 700};
    open();
    OA_CHECK(shown() == "Custom");
    OA_CHECK(pointer.press("settings.ok"));
    OA_CHECK(!overlay.take_screen_size());
    open();
    move(Key::right, 0);
    OA_CHECK(shown() == "1024 x 768");
    OA_CHECK(pointer.press("settings.ok"));
    OA_CHECK((overlay.take_screen_size() == engine::ScreenSize{1024, 768}));

    // Full screen has no window size: the slider opens at the one stored.
    overlay.window.size.reset();
    open();
    OA_CHECK(shown() == "1024 x 768");
    move(Key::left, 0);
    OA_CHECK(shown() == "Desktop");
    OA_CHECK(pointer.press("settings.cancel"));
    OA_CHECK(!overlay.take_screen_size());

    // The game's own options store the same setting, and nothing else.
    oa::app::shell::choose_screen_size({800, 600});
    OA_CHECK((prefs::load(profile) == prefs::Values{{"untouched", "kept"}, {key, "800x600"}}));
    OA_CHECK((oa::app::shell::window_choice().stored == engine::ScreenSize{800, 600}));
    oa::ui::game_switch::set_switch_hooks({});
}

/// Settings opens with the performance statistics as the run shows them. OK
/// keeps that state for the run and stores it only when the row was moved.
void test_run_only_statistics() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    const auto profile = oa::test::make_scratch_directory("settings-stats") / "preferences.conf";
    const std::string key("open-annihilation.kingdoms.frame-stats");
    const std::string row("settings.frame-stats");
    prefs::save(profile, {{key, "0"}});
    auto hooks = oa::test::storing_shell(profile);
    hooks.game_controls = true;
    oa::ui::game_switch::set_switch_hooks(hooks);
    std::optional<bool> on_screen;
    oa::ui::settings::Overlay overlay;
    overlay.frame_stats = {&on_screen, [](void* state) {
                               return *static_cast<const std::optional<bool>*>(state);
                           }};
    overlay.open_menu("f2menuskirmish");
    const oa::test::OverlayPointer pointer{overlay};
    const auto opened = [&] {
        OA_CHECK(overlay.open_settings());
        OA_CHECK(pointer.press("settings.nav.developer"));
        const auto shown = oa::test::overlay_control(overlay, row);
        return shown ? shown->text : std::string{};
    };
    const auto accepted = [&] {
        OA_CHECK(pointer.press("settings.ok"));
        const auto* chosen = overlay.take_game_settings();
        OA_CHECK(chosen != nullptr);
        return chosen != nullptr && chosen->frame_stats;
    };

    // Nothing has set the run's state yet: the row is the stored one.
    const std::string off = opened();
    OA_CHECK(!accepted());

    // Shown for the run alone.
    on_screen = true;
    const std::string on = opened();
    OA_CHECK(!on.empty() && on != off);
    OA_CHECK(accepted());
    OA_CHECK(prefs::load(profile)[key] == "0");

    // Turned off in Settings, then hidden for the run while it is stored on.
    OA_CHECK(opened() == on);
    OA_CHECK(pointer.press(row));
    OA_CHECK(!accepted());
    prefs::save(profile, {{key, "1"}});
    on_screen = false;
    OA_CHECK(opened() == off);
    OA_CHECK(!accepted());
    OA_CHECK(prefs::load(profile)[key] == "1");

    // A row that was moved is stored.
    prefs::save(profile, {{key, "0"}});
    OA_CHECK(opened() == off);
    OA_CHECK(pointer.press(row));
    OA_CHECK(accepted());
    OA_CHECK(prefs::load(profile)[key] == "1");
    oa::ui::game_switch::set_switch_hooks({});
}

/// Kingdoms offers three renderers, the three the game has. Legacy 3D's
/// word, stored before it stopped being a renderer, shows as Full 3D and is
/// written as Full 3D's with the next save, whichever setting changed.
void test_kingdoms_offers_three_renderers() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    const auto profile = oa::test::make_scratch_directory("settings-renderer") / "preferences.conf";
    const std::string key(engine::key::renderer);
    const std::string sync(engine::key::vertical_sync);
    prefs::save(profile, {{key, "legacy-3d"}, {sync, "0"}});
    oa::ui::game_switch::set_switch_hooks(oa::test::storing_shell(profile));
    oa::ui::settings::Overlay overlay;
    overlay.open_menu("mainmenu1");
    const oa::test::OverlayPointer pointer{overlay};
    const auto open = [&] {
        OA_CHECK(overlay.open_settings());
        OA_CHECK(pointer.press("settings.nav.graphics"));
        const auto row = oa::test::overlay_control(overlay, "settings.renderer");
        return row ? row->text : std::string{};
    };
    OA_CHECK(open() == "Full 3D");
    OA_CHECK(screen_words(overlay.controls()).find("Legacy 3D") == std::string::npos);
    OA_CHECK(pointer.press("settings.vertical-sync"));
    OA_CHECK(pointer.press("settings.ok"));
    auto saved = prefs::load(profile);
    OA_CHECK(saved[sync] == "1" && saved[key] == "full-3d");
    // The note stays for the game that offered Legacy 3D to tell the player.
    OA_CHECK(saved[std::string(engine::key::renderer_note)] == "legacy-3d");
    OA_CHECK(std::ranges::equal(oa::ui::settings::kingdoms_renderers, engine::renderers));

    // A press takes the level drawn under it.
    OA_CHECK(open() == "Full 3D");
    int levels = 0;
    for (const auto& [word, caption] :
         {std::pair{"software", "Software"},
          {"full-3d", "Full 3D"},
          {"hardware-2d", "Hardware 2D"}})
        for (const auto& part : oa::ui::kit::automation_parts(overlay.controls(), {})) {
            if (part.name != std::string("settings.renderer.") + word)
                continue;
            const auto at = pointer.shown_at(
                part.rect.x + part.rect.width / 2, part.rect.y + part.rect.height / 2
            );
            pointer.click(at.x, at.y);
            const auto row = oa::test::overlay_control(overlay, "settings.renderer");
            OA_CHECK(row && row->text == caption);
            ++levels;
        }
    OA_CHECK(levels == 3);
    OA_CHECK(pointer.choose("settings.renderer", "software"));
    OA_CHECK(pointer.press("settings.ok"));
    saved = prefs::load(profile);
    OA_CHECK(saved[key] == "software");
    OA_CHECK(open() == "Software");
    oa::ui::game_switch::set_switch_hooks({});
}

/// A stored renderer always wins. Without one, only a person playing on
/// their own profile starts with the default both games share.
void test_the_renderer_a_start_takes() {
    namespace engine = oa::ui::engine_settings;
    using oa::ui::settings::read_kingdoms_settings;
    using oa::ui::settings::starting_renderer;
    const std::string key(engine::key::renderer);
    const auto nothing = read_kingdoms_settings({}, {.players_own_profile = true});
    OA_CHECK(starting_renderer(nothing, true) == engine::Renderer::full_3d);
    OA_CHECK(!starting_renderer(nothing, false));
    for (const bool attended : {true, false}) {
        const auto start = [&](const char* word) {
            return starting_renderer(read_kingdoms_settings({{key, word}}, {}), attended);
        };
        OA_CHECK(start("software") == engine::Renderer::software);
        OA_CHECK(start("hardware-2d") == engine::Renderer::hardware_2d);
        OA_CHECK(start("full-3d") == engine::Renderer::full_3d);
        OA_CHECK(start("legacy-3d") == engine::Renderer::full_3d);
    }
}

/// The size Kingdoms kept for itself becomes the one both games share.
void test_the_old_screen_size_moves() {
    namespace engine = oa::ui::engine_settings;
    using oa::platform::preferences::Values;
    const std::string key(engine::key::screen_size);
    const std::string width = "VisualOptions\\InGameScreenWidth";
    const std::string height = "VisualOptions\\InGameScreenHeight";
    const auto moved = [](Values profile) {
        OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(profile));
        OA_CHECK(!oa::ui::settings::move_old_kingdoms_settings(profile));
        return profile;
    };
    OA_CHECK((moved({{width, "1024"}, {height, "768"}}) == Values{{key, "1024x768"}}));
    OA_CHECK(moved({{width, "0"}, {height, "0"}}).empty());
    OA_CHECK(moved({{width, "8193"}, {height, "768"}}).empty());
    OA_CHECK(moved({{width, "1024"}}).empty());
    OA_CHECK(moved({{height, "768"}}).empty());
    OA_CHECK(
        (moved({{key, "800x600"}, {width, "1024"}, {height, "768"}}) == Values{{key, "800x600"}})
    );
}

/// A link to the Library opens it on the tab the link names, and Settings
/// opens again on the page it was left on.
void test_library_links_and_the_last_page() {
    using oa::ui::settings::Overlay;
    LibraryProbe probe;
    oa::ui::game_switch::set_switch_hooks(probe_hooks(probe));
    const auto checked = [](const Overlay& overlay, std::string_view name) {
        const auto control = oa::test::overlay_control(overlay, name);
        return control && control->checked;
    };
    // Controls has no Library link for its key layout while Kingdoms is
    // shown: its one button opens Kingdoms' own key bindings page.
    {
        Overlay overlay;
        overlay.open_menu("mainmenu1");
        OA_CHECK(overlay.open_settings());
        const oa::test::OverlayPointer pointer{overlay};
        OA_CHECK(pointer.press("settings.nav.controls"));
        OA_CHECK(!oa::test::overlay_control(overlay, "settings.key-layout.change"));
        const auto edit = oa::test::overlay_control(overlay, "settings.key-layout.edit");
        OA_CHECK(edit && edit->text == "Kingdoms key bindings…");
        OA_CHECK(pointer.press("settings.key-layout.edit"));
        OA_CHECK(overlay.take_key_bindings_request());
    }
    for (const auto& [section, link, tab] :
         {std::array{"settings.nav.language", "settings.more-in-library", "library.tab.languages"},
          {"settings.nav.downloads", "settings.registries-in-library", "library.tab.registries"}}) {
        Overlay overlay;
        overlay.open_menu("mainmenu1");
        OA_CHECK(overlay.open_settings());
        const oa::test::OverlayPointer pointer{overlay};
        OA_CHECK(pointer.press(section));
        OA_CHECK(pointer.press(link));
        OA_CHECK(checked(overlay, tab));
    }
    Overlay overlay;
    OA_CHECK(overlay.display().frame_rate == 60);
    overlay.open_menu("mainmenu1");
    OA_CHECK(overlay.open_settings());
    const oa::test::OverlayPointer pointer{overlay};
    OA_CHECK(pointer.press("settings.nav.mods"));
    OA_CHECK(pointer.press("settings.cancel"));
    OA_CHECK(overlay.open_settings());
    OA_CHECK(checked(overlay, "settings.nav.mods"));
    // The list's one tab stop is that page too.
    OA_CHECK(overlay.key(Key::tab));
    OA_CHECK(overlay.key(Key::back_tab));
    OA_CHECK(overlay.key(Key::down));
    OA_CHECK(overlay.key(Key::space));
    OA_CHECK(checked(overlay, "settings.nav.common"));
    oa::ui::game_switch::set_switch_hooks({});
}

} // namespace

/// A dialog's picture that shows a doubled smaller one has every even block
/// of two by two pixels in one colour.
bool holds_single_pixels(const oa::ui::paint::Canvas& picture) {
    using oa::ui::paint::pixel_at;
    for (int y = 0; y + 1 < picture.height; y += 2)
        for (int x = 0; x + 1 < picture.width; x += 2) {
            const auto first = pixel_at(picture, x, y);
            if (first != pixel_at(picture, x + 1, y) || first != pixel_at(picture, x, y + 1))
                return true;
        }
    return false;
}

/// A profile with the modern fonts on, which let Auto draw at 150%.
std::filesystem::path modern_profile(const char* name) {
    const auto profile = oa::test::make_scratch_directory(name) / "preferences.conf";
    oa::platform::preferences::save(
        profile, {{std::string(oa::ui::engine_settings::key::modern_fonts), "1"}}
    );
    return profile;
}

/// The dialogs lie centred in the window, at its pixels and the interface
/// size, and take the pointer there.
void test_dialogs_follow_the_window() {
    namespace kit = oa::ui::kit;
    using kit::SizeClass;

    struct Window {
        int32_t width, height;
        float density;
        int32_t scale_percent;
        SizeClass size_class;
    };

    // A dense display doubles the pixels of the same arrangement.
    constexpr std::array<Window, 4> windows{
        {{640, 480, 1.0F, 100, SizeClass::compact},
         {800, 600, 1.0F, 100, SizeClass::regular},
         {1600, 1200, 1.0F, 150, SizeClass::large},
         {1600, 1200, 2.0F, 200, SizeClass::regular}}
    };
    const auto profile = modern_profile("settings-window");
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.request.playing = GameShown::kingdoms;
    hooks.request.profile = &profile;
    oa::ui::game_switch::set_switch_hooks(hooks);
    for (const Window& window : windows) {
        oa::ui::settings::Overlay overlay;
        overlay.open_menu("mainmenu1");
        kit::Viewport canvas;
        canvas.width = window.width;
        canvas.height = window.height;
        canvas.density = window.density;
        overlay.place_in(canvas);
        const auto& sized = kit::metrics_of(window.size_class);
        const auto centred = [&](int32_t width, int32_t height) {
            const auto& place = overlay.place();
            const kit::Rect expected = kit::to_canvas({0, 0, width, height}, window.scale_percent);
            OA_CHECK(place.width == expected.width && place.height == expected.height);
            OA_CHECK(place.x == (window.width - expected.width) / 2);
            OA_CHECK(place.y == (window.height - expected.height) / 2);
        };
        const auto drawn = [&] {
            const auto picture = overlay.draw_dialog();
            OA_CHECK(picture.width == overlay.place().width);
            OA_CHECK(picture.height == overlay.place().height);
            OA_CHECK(holds_single_pixels(picture));
        };
        const oa::test::OverlayPointer pointer{overlay, {}, window.scale_percent};

        OA_CHECK(!overlay.dialog_open());
        OA_CHECK(overlay.open_settings());
        OA_CHECK(overlay.dialog_open());
        centred(sized.dialog_width, sized.dialog_height);
        drawn();
        OA_CHECK(pointer.press("settings.ok"));
        OA_CHECK(!overlay.dialog_open());

        OA_CHECK(overlay.handle(Action::open_library));
        kit::Viewport scaled = canvas;
        scaled.scale_percent = window.scale_percent;
        const auto library = oa::ui::library::window_size(kit::frame_of(scaled));
        centred(library.x, library.y);
        drawn();
        (void)overlay.key(Key::escape);
        OA_CHECK(!overlay.dialog_open());

        // A press beside a button leaves the dialog open, at its edge too.
        overlay.notice("oa_box_test", "Notice", "The window's own pixels.");
        OA_CHECK(overlay.place().x == (window.width - overlay.place().width) / 2);
        OA_CHECK(overlay.place().y == (window.height - overlay.place().height) / 2);
        drawn();
        const auto ok = oa::test::overlay_control(overlay, "prompt.ok").value_or(kit::Control{});
        const auto corner = pointer.shown_at(ok.rect.x, ok.rect.y);
        pointer.click(corner.x - 1, corner.y);
        OA_CHECK(overlay.dialog_open());
        pointer.click(corner.x, corner.y);
        OA_CHECK(!overlay.dialog_open());
    }
    oa::ui::game_switch::set_switch_hooks({});
}

/// Interface size draws the dialogs larger while it is chosen, Cancel takes
/// it back and OK keeps it.
void test_interface_size_scales_the_dialogs() {
    namespace kit = oa::ui::kit;

    // The shell saves what OK accepts.
    struct Shell {
        std::filesystem::path profile{modern_profile("settings-interface-size")};
        oa::ui::settings::ProfileSettings stored{
            oa::ui::settings::read_kingdoms_settings(oa::platform::preferences::load(profile), {})
        };
    } shell;

    oa::ui::game_switch::SwitchHooks hooks;
    hooks.request.playing = GameShown::kingdoms;
    hooks.request.profile = &shell.profile;
    hooks.context = &shell;
    hooks.settings = &shell.stored;
    hooks.accept_settings =
        [](void* context, const oa::ui::engine_settings::EngineSettings& chosen, bool restored) {
            auto& owner = *static_cast<Shell*>(context);
            (void)oa::ui::settings::accept_kingdoms_settings(
                owner.profile, owner.stored, chosen, restored, {}
            );
        };
    oa::ui::game_switch::set_switch_hooks(hooks);
    oa::ui::settings::Overlay overlay;
    overlay.open_menu("mainmenu1");
    kit::Viewport canvas;
    canvas.width = 1600;
    canvas.height = 1200;
    overlay.place_in(canvas);
    const int32_t whole = kit::metrics_of(kit::SizeClass::large).dialog_width;
    const int32_t twice = 2 * kit::metrics_of(kit::SizeClass::regular).dialog_width;
    const auto choose = [&](std::string_view size, int32_t before) {
        OA_CHECK(overlay.open_settings());
        OA_CHECK(overlay.place().width == whole * before / 100);
        const oa::test::OverlayPointer pointer{overlay, {}, before};
        OA_CHECK(pointer.press("settings.nav.user-interface"));
        const auto drawn = overlay.revision();
        OA_CHECK(pointer.choose("settings.interface-size", size));
        OA_CHECK(overlay.revision() != drawn);
    };
    choose("200", 150);
    OA_CHECK(overlay.place().width == twice);
    (void)overlay.key(Key::escape);
    choose("100", 150);
    OA_CHECK(overlay.place().width == whole);
    OA_CHECK((oa::test::OverlayPointer{overlay, {}, 100}).press("settings.ok"));
    OA_CHECK(!overlay.dialog_open());
    OA_CHECK(overlay.display().interface_percent == 100);
    OA_CHECK(overlay.open_settings());
    OA_CHECK(overlay.place().width == whole);
    // The dialog moves with the window, and is drawn again only then.
    const auto drawn = overlay.revision();
    overlay.place_in(canvas);
    OA_CHECK(overlay.revision() == drawn);
    canvas.width = 1400;
    overlay.place_in(canvas);
    OA_CHECK(overlay.revision() != drawn);
    OA_CHECK(overlay.place().x == (canvas.width - whole) / 2);
    oa::ui::game_switch::set_switch_hooks({});
}

int main(int argc, char** argv) {
    if (argc < 2)
        return 1;
    const std::string text = read_file(argv[1]);
    OA_CHECK(!text.empty());
    test_choice(text);
    test_menus(text);
    test_targets();
    test_pictures();
    test_overlay_marks();
    test_package_count();
    test_refusals();
    test_overlay();
    test_library_hooks();
    test_library_uninstall();
    test_old_settings_move_once();
    test_kingdoms_writes_the_shared_keys();
    test_the_game_reads_the_unit_limit();
    test_accepted_settings_are_saved();
    test_every_menu_opens_one_dialog();
    test_screen_size_is_a_choice();
    test_kingdoms_offers_three_renderers();
    test_run_only_statistics();
    test_the_renderer_a_start_takes();
    test_the_old_screen_size_moves();
    test_library_links_and_the_last_page();
    test_dialogs_follow_the_window();
    test_interface_size_scales_the_dialogs();
    return oa::test::check_exit_status();
}
