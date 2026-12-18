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
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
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
    oa::ui::kit::set_active_tone_set(oa::ui::kit::ToneSet::neutral);
    const oa::ui::kit::Colour neutral_ink = oa::ui::kit::colour::text;
    const auto menu = oa::ui::settings::open_menu("mainmenu", {});
    require_screen(text, menu);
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

    Screen keys = oa::ui::settings::open_menu("mainmenu", both);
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

    Screen pad_step = oa::ui::settings::open_menu("mainmenu", both);
    pad_step.focus = 1;
    OA_CHECK(oa::ui::settings::press_pad(pad_step, PadButton::up) == Action::none);
    OA_CHECK(pad_step.focus == 0);
    OA_CHECK(oa::ui::settings::press_pad(pad_step, PadButton::cancel) == Action::cancel);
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

oa::ui::settings::PackageActionResult act_on_one(
    void* context,
    oa::ui::library::Action action,
    const oa::ui::library::Library&,
    const oa::ui::library::EntryId&
) {
    auto& probe = *static_cast<LibraryProbe*>(context);
    ++probe.calls;
    probe.action = action;
    oa::ui::settings::PackageActionResult result;
    if (probe.refuse) {
        result.problem = oa::ui::library::UninstallProblem::outside;
        return result;
    }
    result.reload = true;
    return result;
}

oa::ui::settings::SwitchHooks probe_hooks(LibraryProbe& probe) {
    oa::ui::settings::SwitchHooks hooks;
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

/// Opening the Library reads its packages once. Play now asks the hook and reads again.
/// With no hooks the package tabs stay hidden, and a shipped run prints no Library lines.
void test_library_hooks() {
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
    OA_CHECK(probe.reads == 1);
    OA_CHECK(captured.str().find("Library mods") == std::string::npos);
    OA_CHECK(captured.str().find("Library library.tab") == std::string::npos);
    OA_CHECK(named_control(overlay.controls(), "library.tab.mods") != nullptr);
    OA_CHECK(press_named(overlay, "library.tab.mods"));
    OA_CHECK(press_named(overlay, "library.row.ridge"));
    OA_CHECK(press_named(overlay, "library.action.play-now"));
    OA_CHECK(probe.calls == 1);
    OA_CHECK(probe.action == oa::ui::library::Action::play_now);
    OA_CHECK(probe.reads == 2);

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
    test_library_hooks();
    test_library_uninstall();
    return oa::test::check_exit_status();
}
