// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed options and control navigation.
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/ingame_menus/settings_rows.hpp"
#include "control_pool.hpp"
#include "defaults.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include <fstream>
#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
namespace opt = oa::kingdoms::ui::screens_options;
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;
using oa::kingdoms::platform::Options;
using opt::Screen;
using oa::AssetStore;

/// The sizes a display of 1600 by 1200 offers, as the host gives them.
const std::vector<opt::Size> five_sizes{
    {640, 480}, {800, 600}, {1024, 768}, {1280, 1024}, {1600, 1200}
};

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/screens/options/tests/cases/options_test.txt"
};

enum InterfaceDefaultsBuffer : int8_t { interface_defaults_settings };

struct InterfaceDefaultsCase {
    const char* name{};
    oa::test::Ref self{};
    /// Index into interface_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& interface_defaults_cases =
    reference_file.cases<InterfaceDefaultsCase, 1>("interface_defaults");
inline const auto& interface_defaults_changes = reference_file.changes<20>("interface_defaults");

enum MusicDefaultsBuffer : int8_t { music_defaults_settings };

struct MusicDefaultsCase {
    const char* name{};
    oa::test::Ref self{};
    /// Index into music_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& music_defaults_cases =
    reference_file.cases<MusicDefaultsCase, 1>("music_defaults");
inline const auto& music_defaults_changes = reference_file.changes<5>("music_defaults");

enum SoundDefaultsBuffer : int8_t { sound_defaults_settings };

struct SoundDefaultsCase {
    const char* name{};
    oa::test::Ref self{};
    /// Index into sound_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& sound_defaults_cases =
    reference_file.cases<SoundDefaultsCase, 1>("sound_defaults");
inline const auto& sound_defaults_changes = reference_file.changes<6>("sound_defaults");

enum VisualDefaultsBuffer : int8_t { visual_defaults_settings };

struct VisualDefaultsCase {
    const char* name{};
    oa::test::Ref self{};
    /// Index into visual_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into visual_defaults_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VisualDefaultsCalled : uint8_t { visual_defaults_calls_language };

inline const auto& visual_defaults_cases =
    reference_file.cases<VisualDefaultsCase, 1>("visual_defaults");
inline const auto& visual_defaults_changes = reference_file.changes<29>("visual_defaults");
inline const auto& visual_defaults_calls =
    reference_file.calls<VisualDefaultsCalled, 1, 1>("visual_defaults");

enum MusicOpenOptionsBuffer : int8_t {
    music_open_options_page,
    music_open_options_owner,
    music_open_options_control
};

struct MusicOpenOptionsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref parent{};
    uint32_t options{};
    oa::test::Ref result{};
    /// Index into music_open_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into music_open_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MusicOpenOptionsCalled : uint8_t {
    music_open_options_calls_construct,
    music_open_options_calls_submit,
    music_open_options_calls_find,
    music_open_options_calls_active,
    music_open_options_calls_place,
    music_open_options_calls_maximum,
    music_open_options_calls_refresh
};

inline const auto& music_open_options_cases =
    reference_file.cases<MusicOpenOptionsCase, 1>("music_open_options");
inline const auto& music_open_options_changes = reference_file.changes<17>("music_open_options");
inline const auto& music_open_options_calls =
    reference_file.calls<MusicOpenOptionsCalled, 3, 10>("music_open_options");

enum MusicRefreshBuffer : int8_t {
    music_refresh_page,
    music_refresh_settings,
    music_refresh_slider,
    music_refresh_check,
    music_refresh_unit,
    music_refresh_label,
    music_refresh_table
};

struct MusicRefreshCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref page_settings{};
    oa::test::Ref page_slider{};
    oa::test::Ref page_check{};
    oa::test::Ref page_label{};
    /// Bit pattern.
    uint32_t page_scale{};
    /// Bit pattern.
    uint32_t page_span{};
    int32_t settings_volume{};
    uint8_t settings_enabled{};
    uint8_t settings_speech{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t check_state{};
    int32_t check_count{};
    int32_t unit_state{};
    int32_t unit_count{};
    oa::test::Ref label_methods{};
    /// Index into music_refresh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into music_refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MusicRefreshCalled : uint8_t {
    music_refresh_calls_find,
    music_refresh_calls_enable,
    music_refresh_calls_disable,
    music_refresh_calls_caption
};

inline const auto& music_refresh_cases = reference_file.cases<MusicRefreshCase, 4>("music_refresh");
inline const auto& music_refresh_changes = reference_file.changes<8>("music_refresh");
inline const auto& music_refresh_calls =
    reference_file.calls<MusicRefreshCalled, 3, 12>("music_refresh");

// Caption argument text in case order.
constexpr const char* music_captions[] = {"0", "50", "100", "99"};

enum SoundRefreshBuffer : int8_t {
    sound_refresh_page,
    sound_refresh_settings,
    sound_refresh_slider,
    sound_refresh_check,
    sound_refresh_unit,
    sound_refresh_label,
    sound_refresh_table
};

struct SoundRefreshCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref page_settings{};
    oa::test::Ref page_check{};
    oa::test::Ref page_unit{};
    oa::test::Ref page_slider{};
    oa::test::Ref page_label{};
    /// Bit pattern.
    uint32_t page_scale{};
    /// Bit pattern.
    uint32_t page_span{};
    int32_t settings_volume{};
    uint8_t settings_enabled{};
    uint8_t settings_speech{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t check_state{};
    int32_t check_count{};
    int32_t unit_state{};
    int32_t unit_count{};
    oa::test::Ref label_methods{};
    /// Index into sound_refresh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sound_refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SoundRefreshCalled : uint8_t {
    sound_refresh_calls_find,
    sound_refresh_calls_enable,
    sound_refresh_calls_disable,
    sound_refresh_calls_caption
};

inline const auto& sound_refresh_cases = reference_file.cases<SoundRefreshCase, 5>("sound_refresh");
inline const auto& sound_refresh_changes = reference_file.changes<15>("sound_refresh");
inline const auto& sound_refresh_calls =
    reference_file.calls<SoundRefreshCalled, 3, 15>("sound_refresh");

// Caption argument text in case order.
constexpr const char* sound_captions[] = {"0", "50", "100", "98", "50"};

template <class Settings, class Case, class Change, class Reset>
void reset(const Case& sample, const Change* changes, Reset apply) {
    std::array<uint8_t, sizeof(Settings)> bytes{};
    bytes.fill(0xa5);
    Settings settings{};
    std::memcpy(&settings, bytes.data(), bytes.size());
    for (unsigned i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        bytes.at(change.offset) = change.value;
    }
    apply(settings);
    OA_CHECK(std::memcmp(&settings, bytes.data(), bytes.size()) == 0);
}

void defaults() {
    for (const auto& c : interface_defaults_cases)
        reset<opt::messages::InterfaceSettings>(
            c, interface_defaults_changes, opt::interface_defaults
        );
    for (const auto& c : music_defaults_cases)
        reset<opt::messages::MusicSettings>(c, music_defaults_changes, opt::music_defaults);
    for (const auto& c : sound_defaults_cases)
        reset<opt::messages::SoundSettings>(c, sound_defaults_changes, opt::sound_defaults);
    for (const auto& c : visual_defaults_cases)
        reset<opt::messages::VisualSettings>(c, visual_defaults_changes, [&](auto& v) {
            opt::defs_init_language_defaults(
                v, visual_defaults_calls[c.first_call].result.offset != 0
            );
        });
}

Widget control(const Screen& screen, std::string_view name, Kind kind) {
    auto page = screen.drawing();
    for (const auto& w : page.children)
        if (w.name.text == name && w.kind == kind)
            return w;
    throw std::runtime_error(std::string(screen.page()) + " missing " + std::string(name));
}

std::string label(const Screen& screen, std::string_view name) {
    auto w = control(screen, name, Kind::static_widget);
    return w.texts.at(static_cast<size_t>(w.state)).text.text;
}

/// A battle plays the saved choices of the Visual page, and the language's
/// own where none is saved.
void visuals_of_a_battle() {
    const auto played = [](const Options& prefs) {
        const auto visuals = opt::battle_visuals(prefs);
        return std::pair<int, int>(visuals.show_blood, visuals.anti_alias);
    };
    Options prefs;
    OA_CHECK(played(prefs) == std::pair(1, 1));
    prefs.set_dword("VisualOptions", "AntiAlias", 0);
    OA_CHECK(played(prefs) == std::pair(1, 0));
    prefs.set_text("InterfaceOptions", "Language", "German");
    OA_CHECK(played(prefs) == std::pair(0, 0));
    prefs.set_dword("VisualOptions", "PixelSamplingRate", 1);
    prefs.set_dword("VisualOptions", "AntiAlias", 1);
    OA_CHECK(played(prefs) == std::pair(1, 1));
    const auto drawn = [](const Options& saved) {
        const auto visuals = opt::battle_visuals(saved);
        return std::array<int, 3>{visuals.damage_bars, visuals.draw_shadows, visuals.shading};
    };
    OA_CHECK(drawn(prefs) == (std::array{0, 1, 1}));
    prefs.set_dword("VisualOptions", "DisplayDamageBars", 1);
    prefs.set_dword("VisualOptions", "DrawShadows", 0);
    OA_CHECK(drawn(prefs) == (std::array{1, 0, 1}));
    prefs.set_dword("VisualOptions", "DoShading", 0);
    OA_CHECK(drawn(prefs) == (std::array{1, 0, 0}));
}

/// A battle plays the saved choices of the Interface page, and the defaults where none is
/// saved. The button for orders is not among them.
void interface_of_a_battle() {
    using Settings = opt::messages::InterfaceSettings;
    const auto same = [](const Settings& a, const Settings& b) {
        return std::memcmp(&a, &b, sizeof a) == 0;
    };
    Settings expected{};
    opt::interface_defaults(expected);
    Options prefs;
    OA_CHECK(same(opt::battle_interface(prefs), expected));
    const auto takes = [&](const char* name, auto Settings::* choice) {
        const int other = expected.*choice == 1 ? 0 : 1;
        prefs.set_dword("InterfaceOptions", name, static_cast<uint32_t>(other));
        expected.*choice = static_cast<std::remove_reference_t<decltype(expected.*choice)>>(other);
        OA_CHECK(same(opt::battle_interface(prefs), expected));
    };
    takes("ChatLevel", &Settings::chat_level);
    takes("UseDefaultAlt", &Settings::use_default_alt);
    takes("DisplayOnScreenClock", &Settings::display_clock);
    takes("TextScrollTime", &Settings::text_scroll_time);
    takes("MaxTextLines", &Settings::max_text_lines);
    takes("ScrollSpeed", &Settings::scroll_speed);
    takes("GameSpeed", &Settings::game_speed);
}

void click(Screen& s, int x, int y) {
    s.move(x, y);
    s.press(x, y);
    s.release(x, y);
}

void click(Screen& s, const Widget& w) {
    click(s, w.x + w.width / 2, w.y + w.height / 2);
}

void click(Screen& s, std::string_view name, Kind kind = Kind::button) {
    click(s, control(s, name, kind));
}

Widget slider(Screen& s, std::string_view name) {
    return control(s, name, Kind::slider);
}

void tab(Screen& s, std::string_view name, std::string_view expected) {
    click(s, name, Kind::radio_button);
    OA_CHECK(s.page() == expected);
    OA_CHECK(!s.closed());
}

void music_controls() {
    using oa::kingdoms::KingdomsSlider;
    using oa::kingdoms::KingdomsWindow;
    using oa::kingdoms::oa_ref32;

    struct Controls {
        KingdomsSlider bar{};
        KingdomsWindow check{}, label{};
        int finds{};
    };

    for (const auto& c : music_open_options_cases) {
        Controls controls;
        oa::kingdoms::ui::frontend::screens::ScreenHooks hooks{};
        hooks.context = &controls;
        hooks.find_child = [](
                               void* context, KingdomsWindow*, const char* name, const char* kind
                           ) -> KingdomsWindow* {
            auto& items = *static_cast<Controls*>(context);
            ++items.finds;
            if (std::string_view(name) == "MusicVolume" && std::string_view(kind) == "Slider")
                return &items.bar.window;
            if (std::string_view(name) == "MusicOn" && std::string_view(kind) == "CheckBox")
                return &items.check;
            if (std::string_view(name) == "MusicVolumeVal" && std::string_view(kind) == "Static")
                return &items.label;
            return nullptr;
        };
        hooks.identify = [](void* context, const KingdomsWindow* w) -> oa_ref32 {
            auto& items = *static_cast<Controls*>(context);
            return w == &items.bar.window ? 1 : w == &items.check ? 2 : 3;
        };
        hooks.slider = [](void* context, oa_ref32 id) -> KingdomsSlider& {
            OA_CHECK(id == 1);
            return static_cast<Controls*>(context)->bar;
        };
        hooks.set_slider_max = [](void*, KingdomsSlider& bar, int32_t maximum) {
            bar.maximum = maximum;
        };
        oa::kingdoms::ui::frontend::MusicMenu page{};
        opt::bind_music(page, c.options, hooks);
        OA_CHECK(controls.finds == 3);
        OA_CHECK(page.options == c.options);
        OA_CHECK(page.volume == 1 && page.music_on == 2 && page.caption == 3);
        for (unsigned i = 0; i < c.call_count; ++i) {
            const auto& call = music_open_options_calls[c.first_call + i];
            if (call.called == music_open_options_calls_maximum)
                OA_CHECK(controls.bar.maximum == call.arguments[1].offset);
        }
        using Page = decltype(page);
        std::array<uint8_t, sizeof(Page)> expected{};
        for (unsigned i = 0; i < c.change_count; ++i) {
            const auto& change = music_open_options_changes[c.first_change + i];
            if (change.buffer == music_open_options_control) {
                OA_CHECK(change.offset == offsetof(KingdomsSlider, step));
                OA_CHECK(controls.bar.step == change.value);
            } else if (change.buffer == music_open_options_page)
                expected.at(change.offset) = change.value;
        }
        constexpr auto scale = offsetof(Page, scale);
        OA_CHECK(
            std::memcmp(
                reinterpret_cast<const uint8_t*>(&page) + scale,
                expected.data() + scale,
                sizeof(Page) - scale
            ) == 0
        );
    }
}

/// Each control makes the sound its installed screen names, once, as it is pressed.
void control_sounds(const AssetStore& store) {
    Options prefs;
    std::vector<std::string> heard;
    bool cut_short = false;
    const auto listen = [&](Screen& s) {
        s.on_sound([&](const std::string& name, bool closing) {
            if (name != "Default") // the installed screens' word for no sound
                heard.push_back(name);
            cut_short = closing;
        });
    };
    const auto one = [&](std::string_view name) {
        OA_CHECK(heard == std::vector<std::string>{std::string(name)});
        heard.clear();
    };
    Screen s(store, prefs, {});
    listen(s);
    tab(s, "Music", "musicoptions");
    one("menubutton.wav");
    click(s, "SetDefaults");
    one("reset.wav");
    click(s, "decbutton", Kind::scroll_button);
    one("scrolldown.wav");
    click(s, "incbutton", Kind::scroll_button);
    one("scrollup.wav");
    click(s, "MusicOn", Kind::check_box);
    OA_CHECK(heard.empty());
    tab(s, "Sound", "soundoptions");
    one("menubutton.wav");
    tab(s, "Visual", "visualoptions");
    one("menubutton.wav");
    tab(s, "Interface", "interfaceoptions");
    one("menubutton.wav");
    // The page already shown stays pressed and says nothing.
    click(s, "Interface", Kind::radio_button);
    OA_CHECK(heard.empty());
    const auto cancel = control(s, "Cancel", Kind::button);
    s.press(cancel.x + 1, cancel.y + 1);
    one("cancel.wav");
    OA_CHECK(!cut_short);
    s.release(cancel.x + 1, cancel.y + 1);
    OA_CHECK(s.closed() && heard.empty());

    for (const bool escape : {false, true}) {
        Screen keyed(store, prefs, {});
        listen(keyed);
        keyed.finish(escape);
        OA_CHECK(keyed.closed() && keyed.accepted() == !escape);
        one(escape ? "cancel.wav" : "ok.wav");
        // The key lets the button go at once, and the box with it.
        OA_CHECK(cut_short);
    }
    // Without a player the screen is silent and still works.
    Screen silent(store, prefs, {});
    tab(silent, "Music", "musicoptions");
}

void audio(const AssetStore& store) {
    static_assert(std::size(music_captions) == oa::test::row_count<decltype(music_refresh_cases)>);
    for (size_t i = 0; i < std::size(music_refresh_cases); ++i) {
        const auto& c = music_refresh_cases[i];
        Options prefs;
        prefs.set_dword("MusicOptions", "MusicOn", c.settings_enabled);
        prefs.set_dword("MusicOptions", "MusicVolume", static_cast<uint32_t>(c.settings_volume));
        Screen s(store, prefs, {});
        tab(s, "Music", "musicoptions");
        const auto bar = slider(s, "MusicVolume");
        const auto* calls = music_refresh_calls + c.first_call;
        OA_CHECK(c.call_count == 3);
        OA_CHECK(calls[0].called == music_refresh_calls_find);
        OA_CHECK(calls[1].called == music_refresh_calls_caption);
        OA_CHECK(label(s, "MusicVolumeVal") == music_captions[i]);
        OA_CHECK(
            calls[2].called ==
            (bar.state ? music_refresh_calls_enable : music_refresh_calls_disable)
        );
        for (const auto* child : {"incbutton", "decbutton", "sbutton"})
            OA_CHECK(control(s, child, Kind::scroll_button).state == bar.state);
        OA_CHECK(bar.maximum == c.slider_maximum);
        OA_CHECK(bar.step == 1);
        OA_CHECK(c.change_count == 2);
        for (unsigned j = 0; j < c.change_count; ++j) {
            const auto& change = music_refresh_changes[c.first_change + j];
            if (change.buffer == music_refresh_slider)
                OA_CHECK(bar.value == change.value);
            else if (change.buffer == music_refresh_check)
                OA_CHECK(control(s, "MusicOn", Kind::check_box).state == change.value);
            else
                OA_CHECK(false);
        }
    }
    static_assert(std::size(sound_captions) == oa::test::row_count<decltype(sound_refresh_cases)>);
    for (size_t i = 0; i < std::size(sound_refresh_cases); ++i) {
        const auto& c = sound_refresh_cases[i];
        Options prefs;
        prefs.set_dword("SoundOptions", "SoundMode", c.settings_enabled);
        prefs.set_dword("SoundOptions", "SpeechFXOn", c.settings_speech);
        prefs.set_dword("SoundOptions", "SoundVolume", static_cast<uint32_t>(c.settings_volume));
        Screen s(store, prefs, {});
        tab(s, "Sound", "soundoptions");
        const auto bar = slider(s, "SoundVolume");
        const auto* calls = sound_refresh_calls + c.first_call;
        OA_CHECK(c.call_count == 3);
        OA_CHECK(calls[0].called == sound_refresh_calls_find);
        OA_CHECK(calls[1].called == sound_refresh_calls_caption);
        OA_CHECK(label(s, "SoundVolumeVal") == sound_captions[i]);
        OA_CHECK(
            calls[2].called ==
            (bar.state ? sound_refresh_calls_enable : sound_refresh_calls_disable)
        );
        for (const auto* child : {"incbutton", "decbutton", "sbutton"})
            OA_CHECK(control(s, child, Kind::scroll_button).state == bar.state);
        OA_CHECK(bar.maximum == c.slider_maximum);
        OA_CHECK(bar.step == 1);
        OA_CHECK(c.change_count == 3);
        for (unsigned j = 0; j < c.change_count; ++j) {
            const auto& change = sound_refresh_changes[c.first_change + j];
            if (change.buffer == sound_refresh_slider)
                OA_CHECK(bar.value == change.value);
            else if (change.buffer == sound_refresh_check)
                OA_CHECK(control(s, "SoundOn", Kind::check_box).state == change.value);
            else if (change.buffer == sound_refresh_unit)
                OA_CHECK(control(s, "UnitSounds", Kind::check_box).state == change.value);
            else
                OA_CHECK(false);
        }
    }
}

void passive(Screen& s, size_t count) {
    auto page = s.drawing();
    OA_CHECK(page.children.size() == count);
    const auto name = std::string(s.page());
    for (const auto& w : page.children) {
        if (w.kind == Kind::group_box || w.kind == Kind::static_widget ||
            w.kind == Kind::list_box) {
            // A group can be covered by its own radio buttons.
            bool pressed = false;
            for (int y = w.y; y < w.y + w.height && !pressed; ++y) {
                for (int x = w.x; x < w.x + w.width; ++x) {
                    if (std::any_of(
                            page.children.begin(), page.children.end(), [&](const auto& other) {
                                return (other.kind == Kind::radio_button ||
                                        other.kind == Kind::slider || other.kind == Kind::button ||
                                        other.kind == Kind::check_box) &&
                                       x >= other.x && x < other.x + other.width && y >= other.y &&
                                       y < other.y + other.height;
                            }
                        ))
                        continue;
                    click(s, x, y);
                    pressed = true;
                    break;
                }
            }
            OA_CHECK(pressed);
            OA_CHECK(!s.closed() && s.page() == name);
        }
    }
}

void toggle(Screen& s, std::string_view name, int before, int after) {
    auto w = control(s, name, Kind::check_box);
    OA_CHECK(w.state == before);
    click(s, w);
    OA_CHECK(control(s, name, Kind::check_box).state == after);
}

enum TrackPressBuffer : int8_t {
    track_press_slider,
    track_press_incbutton,
    track_press_decbutton,
    track_press_sbutton
};

struct TrackPressCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t incbutton_x{};
    int32_t incbutton_y{};
    int32_t incbutton_width{};
    int32_t incbutton_height{};
    int32_t decbutton_x{};
    int32_t decbutton_y{};
    int32_t decbutton_width{};
    int32_t decbutton_height{};
    int32_t sbutton_x{};
    int32_t sbutton_y{};
    int32_t sbutton_width{};
    int32_t sbutton_height{};
    /// Index into track_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TrackPressCalled : uint8_t { track_press_calls_child, track_press_calls_request };

inline const auto& track_press_cases = reference_file.cases<TrackPressCase, 3>("track_press");
inline const auto& track_press_calls = reference_file.calls<TrackPressCalled, 3, 52>("track_press");

enum SliderDragBuffer : int8_t {
    slider_drag_slider,
    slider_drag_incbutton,
    slider_drag_decbutton,
    slider_drag_sbutton,
    slider_drag_note,
    slider_drag_msg
};

struct SliderDragCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref notice{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t slider_state{};
    int32_t incbutton_x{};
    int32_t incbutton_y{};
    int32_t incbutton_width{};
    int32_t incbutton_height{};
    int32_t decbutton_x{};
    int32_t decbutton_y{};
    int32_t decbutton_width{};
    int32_t decbutton_height{};
    int32_t sbutton_x{};
    int32_t sbutton_y{};
    int32_t sbutton_width{};
    int32_t sbutton_height{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    oa::test::Ref note_event{};
    int32_t msg_x{};
    int32_t msg_y{};
    /// Index into slider_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderDragCalled : uint8_t {
    slider_drag_calls_named,
    slider_drag_calls_child,
    slider_drag_calls_request
};

inline const auto& slider_drag_cases = reference_file.cases<SliderDragCase, 3>("slider_drag");
inline const auto& slider_drag_calls = reference_file.calls<SliderDragCalled, 3, 27>("slider_drag");

enum TrackHoldBuffer : int8_t {
    track_hold_slider,
    track_hold_incbutton,
    track_hold_decbutton,
    track_hold_sbutton
};

struct TrackHoldCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t slider_state{};
    int32_t slider_count{};
    int32_t slider_delay{};
    int32_t incbutton_x{};
    int32_t incbutton_y{};
    int32_t incbutton_width{};
    int32_t incbutton_height{};
    int32_t decbutton_x{};
    int32_t decbutton_y{};
    int32_t decbutton_width{};
    int32_t decbutton_height{};
    int32_t sbutton_x{};
    int32_t sbutton_y{};
    int32_t sbutton_width{};
    int32_t sbutton_height{};
    /// Index into track_hold_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into track_hold_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TrackHoldCalled : uint8_t { track_hold_calls_child, track_hold_calls_request };

inline const auto& track_hold_cases = reference_file.cases<TrackHoldCase, 6>("track_hold");
inline const auto& track_hold_changes = reference_file.changes<1>("track_hold");
inline const auto& track_hold_calls = reference_file.calls<TrackHoldCalled, 3, 69>("track_hold");

enum ThumbPositionBuffer : int8_t {
    thumb_position_slider,
    thumb_position_incbutton,
    thumb_position_decbutton,
    thumb_position_sbutton
};

struct ThumbPositionCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t value{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t incbutton_x{};
    int32_t incbutton_y{};
    int32_t incbutton_width{};
    int32_t incbutton_height{};
    int32_t decbutton_x{};
    int32_t decbutton_y{};
    int32_t decbutton_width{};
    int32_t decbutton_height{};
    int32_t sbutton_x{};
    int32_t sbutton_y{};
    int32_t sbutton_width{};
    int32_t sbutton_height{};
    /// Index into thumb_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into thumb_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ThumbPositionCalled : uint8_t { thumb_position_calls_child };

inline const auto& thumb_position_cases =
    reference_file.cases<ThumbPositionCase, 6>("thumb_position");
inline const auto& thumb_position_changes = reference_file.changes<12>("thumb_position");
inline const auto& thumb_position_calls =
    reference_file.calls<ThumbPositionCalled, 3, 36>("thumb_position");

enum TrackThresholdBuffer : int8_t {
    track_threshold_slider,
    track_threshold_incbutton,
    track_threshold_decbutton,
    track_threshold_sbutton
};

struct TrackThresholdCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t incbutton_x{};
    int32_t incbutton_y{};
    int32_t incbutton_width{};
    int32_t incbutton_height{};
    int32_t decbutton_x{};
    int32_t decbutton_y{};
    int32_t decbutton_width{};
    int32_t decbutton_height{};
    int32_t sbutton_x{};
    int32_t sbutton_y{};
    int32_t sbutton_width{};
    int32_t sbutton_height{};
    /// Index into track_threshold_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TrackThresholdCalled : uint8_t { track_threshold_calls_child, track_threshold_calls_request };

inline const auto& track_threshold_cases =
    reference_file.cases<TrackThresholdCase, 4>("track_threshold");
inline const auto& track_threshold_calls =
    reference_file.calls<TrackThresholdCalled, 3, 65>("track_threshold");

/// Checks the installed track and all three child lookups used when paging.
template <class Case>
void track_geometry(Screen& s, const Case& c, const Widget& bar) {
    OA_CHECK(bar.x == c.slider_x && bar.y == c.slider_y);
    OA_CHECK(bar.width == c.slider_width && bar.height == c.slider_height);
    OA_CHECK(bar.maximum == c.slider_maximum && bar.step == c.slider_step);
    OA_CHECK(bar.value == c.slider_value);
    const auto inc = control(s, "incbutton", Kind::scroll_button);
    const auto dec = control(s, "decbutton", Kind::scroll_button);
    const auto thumb = control(s, "sbutton", Kind::scroll_button);
    OA_CHECK(inc.x == c.incbutton_x && inc.y == c.incbutton_y);
    OA_CHECK(inc.width == c.incbutton_width && inc.height == c.incbutton_height);
    OA_CHECK(dec.x == c.decbutton_x && dec.y == c.decbutton_y);
    OA_CHECK(dec.width == c.decbutton_width && dec.height == c.decbutton_height);
    OA_CHECK(thumb.x == c.sbutton_x && thumb.y == c.sbutton_y);
    OA_CHECK(thumb.width == c.sbutton_width && thumb.height == c.sbutton_height);
}

enum TrackReleaseBuffer : int8_t { track_release_slider, track_release_desktop };

struct TrackReleaseCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t slider_state{};
    int32_t slider_count{};
    int32_t slider_delay{};
    int32_t slider_states{};
    uint32_t desktop_capture{};
    oa::test::Ref current{};
    int32_t result{};
    /// Index into track_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& track_release_cases = reference_file.cases<TrackReleaseCase, 6>("track_release");
inline const auto& track_release_changes = reference_file.changes<12>("track_release");

enum SliderArrowBuffer : int8_t {
    slider_arrow_slider,
    slider_arrow_incbutton,
    slider_arrow_decbutton,
    slider_arrow_sbutton,
    slider_arrow_note
};

struct SliderArrowCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref notice{};
    int32_t slider_x{};
    int32_t slider_y{};
    int32_t slider_width{};
    int32_t slider_height{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t slider_step{};
    int32_t slider_press_x{};
    int32_t slider_press_y{};
    int32_t slider_state{};
    int32_t slider_count{};
    int32_t slider_delay{};
    int32_t incbutton_x{};
    int32_t incbutton_y{};
    int32_t incbutton_width{};
    int32_t incbutton_height{};
    int32_t decbutton_x{};
    int32_t decbutton_y{};
    int32_t decbutton_width{};
    int32_t decbutton_height{};
    int32_t sbutton_x{};
    int32_t sbutton_y{};
    int32_t sbutton_width{};
    int32_t sbutton_height{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    oa::test::Ref note_event{};
    /// Index into slider_arrow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_arrow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SliderArrowCalled : uint8_t { slider_arrow_calls_named, slider_arrow_calls_request };

inline const auto& slider_arrow_cases = reference_file.cases<SliderArrowCase, 16>("slider_arrow");
inline const auto& slider_arrow_changes = reference_file.changes<12>("slider_arrow");
inline const auto& slider_arrow_calls =
    reference_file.calls<SliderArrowCalled, 2, 30>("slider_arrow");

/// Finds the arrow event for a particular position and elapsed delay.
const SliderArrowCase& arrow_event(int source, int code, int value, int count) {
    for (const auto& event : slider_arrow_cases)
        if (event.note_source.buffer == source && event.note_code == code &&
            event.slider_value == value && event.slider_count == count)
            return event;
    throw std::runtime_error("Missing slider arrow event.");
}

/// A delayed press checks the source but makes no position request.
int arrow_value(const SliderArrowCase& event) {
    const auto& last = slider_arrow_calls[event.first_call + event.call_count - 1];
    if (last.called == slider_arrow_calls_request) {
        OA_CHECK(last.arguments[0].buffer == slider_arrow_slider);
        return static_cast<int>(last.arguments[1].offset);
    }
    OA_CHECK(last.called == slider_arrow_calls_named);
    OA_CHECK(last.arguments[0].buffer == event.note_source.buffer);
    return event.slider_value;
}

/// Reads the elapsed delay after a press or release. Only the low byte changes.
int arrow_count(const SliderArrowCase& event) {
    if (!event.change_count)
        return event.slider_count;
    const auto& change = slider_arrow_changes[event.first_change];
    OA_CHECK(event.change_count == 1 && change.buffer == slider_arrow_slider);
    return change.value;
}

/// A track release drops capture but leaves the elapsed delay for the next arrow.
void track_to_arrow(AssetStore& store) {
    constexpr int activated = 1;
    constexpr int released = 200;
    constexpr int repeating = 31;
    for (const auto& track : track_release_cases) {
        for (auto source : {slider_arrow_decbutton, slider_arrow_incbutton}) {
            const auto& press =
                arrow_event(source, activated, track.slider_value, track.slider_count);
            const int x = source == slider_arrow_decbutton ? 268 : 414;
            const int y = 223;
            for (bool hold : {false, true}) {
                Options prefs;
                Screen music(store, prefs, {});
                tab(music, "Music", "musicoptions");
                music.press(track.slider_press_x, track.slider_press_y);
                for (int i = 0; i < track.slider_count; ++i)
                    OA_CHECK(!music.pulse());
                const auto bar = slider(music, "MusicVolume");
                OA_CHECK(bar.state == track.slider_state && bar.value == track.slider_value);
                music.release(track.slider_press_x, track.slider_press_y);
                OA_CHECK(track.change_count == 2);
                const auto& state = track_release_changes[track.first_change];
                const auto& capture = track_release_changes[track.first_change + 1];
                OA_CHECK(state.buffer == track_release_slider);
                OA_CHECK(slider(music, "MusicVolume").state == state.value);
                OA_CHECK(capture.buffer == track_release_desktop);
                // A captured track would be pressed again on pointer re-entry.
                music.move(track.slider_press_x, track.slider_press_y);
                OA_CHECK(
                    slider(music, "MusicVolume").state ==
                    (capture.value ? track.slider_state : state.value)
                );
                OA_CHECK(!music.pulse());
                track_geometry(music, press, slider(music, "MusicVolume"));
                music.press(x, y);
                int expected = arrow_value(press);
                OA_CHECK(slider(music, "MusicVolume").value == expected);
                if (hold) {
                    const auto& repeat = arrow_event(source, activated, expected, repeating);
                    for (int i = arrow_count(press); i < repeat.slider_count; ++i) {
                        OA_CHECK(!music.pulse());
                        OA_CHECK(slider(music, "MusicVolume").value == expected);
                    }
                    track_geometry(music, repeat, slider(music, "MusicVolume"));
                    OA_CHECK(music.pulse());
                    expected = arrow_value(repeat);
                }
                music.release(x, y);
                OA_CHECK(slider(music, "MusicVolume").value == expected);
                OA_CHECK(!music.pulse());
                if (!hold && track.slider_count == 29) {
                    // Releasing the arrow during the delay allows the next press immediately.
                    const auto& reset = arrow_event(source, released, expected, arrow_count(press));
                    const auto& next =
                        arrow_event(source, activated, arrow_value(reset), arrow_count(reset));
                    music.press(x, y);
                    OA_CHECK(slider(music, "MusicVolume").value == arrow_value(next));
                    OA_CHECK(!music.pulse());
                    music.release(x, y);
                }
            }
        }
    }
}

/// Starts each press on a fresh page with its own settings.
void slider_input(AssetStore& store) {
    track_to_arrow(store);
    const std::array<opt::Row, 12> rows{};
    auto open = [&](bool vertical, auto check) {
        if (vertical) {
            Screen info(store, rows);
            check(info, "slider");
        } else {
            Options prefs;
            Screen music(store, prefs, {});
            tab(music, "Music", "musicoptions");
            check(music, "MusicVolume");
        }
    };
    for (const auto& c : thumb_position_cases) {
        const bool vertical = c.slider_height > c.slider_width;
        open(vertical, [&](Screen& s, const char* name) {
            track_geometry(s, c, slider(s, name));
            if (c.value == 0 || c.value == c.slider_maximum) {
                s.press(c.sbutton_x + 1, c.sbutton_y + 1);
                s.move(c.value == 0 ? 0 : 640, 480);
                s.release(0, 0);
            } else {
                click(s, c.value > c.slider_value ? "incbutton" : "decbutton", Kind::scroll_button);
            }
            auto thumb = control(s, "sbutton", Kind::scroll_button);
            OA_CHECK(c.change_count == 2);
            const auto& index = thumb_position_changes[c.first_change];
            const auto& edge = thumb_position_changes[c.first_change + 1];
            OA_CHECK(index.buffer == thumb_position_slider);
            OA_CHECK(slider(s, name).value == index.value);
            OA_CHECK(edge.buffer == thumb_position_sbutton);
            const int old = vertical ? c.sbutton_y : c.sbutton_x;
            // The low byte of the moving coordinate changes. The other bytes and axis stay put.
            const int expected = old - static_cast<uint8_t>(old) + edge.value;
            OA_CHECK(thumb.x == (vertical ? c.sbutton_x : expected));
            OA_CHECK(thumb.y == (vertical ? expected : c.sbutton_y));
            OA_CHECK(thumb_position_calls[c.first_call].result.buffer == thumb_position_sbutton);
        });
    }
    for (const auto& c : track_threshold_cases) {
        Options prefs;
        Screen visual(store, prefs, {five_sizes});
        tab(visual, "Visual", "visualoptions");
        if (c.slider_value)
            click(visual, "incbutton", Kind::scroll_button);
        track_geometry(visual, c, slider(visual, "ScreenSizeSlider"));
        const auto& last = track_threshold_calls[c.first_call + c.call_count - 1];
        const auto expected = last.called == track_threshold_calls_request
                                  ? last.arguments[1].offset
                                  : c.slider_value;
        click(visual, c.slider_press_x, c.slider_press_y);
        OA_CHECK(slider(visual, "ScreenSizeSlider").value == expected);
        OA_CHECK(label(visual, "ScreenSizeVal") == (expected ? "640x480" : "Desktop"));
    }
    for (const auto& c : track_press_cases) {
        open(c.slider_height > c.slider_width, [&](Screen& s, const char* name) {
            track_geometry(s, c, slider(s, name));
            const auto& request = track_press_calls[c.first_call + c.call_count - 1];
            OA_CHECK(request.called == track_press_calls_request);
            const auto expected = request.arguments[1].offset;
            s.press(c.slider_press_x, c.slider_press_y);
            OA_CHECK(slider(s, name).state == 1);
            OA_CHECK(slider(s, name).value == expected);
            s.release(c.slider_press_x, c.slider_press_y);
            OA_CHECK(slider(s, name).state == 2);
            OA_CHECK(slider(s, name).value == expected);
            OA_CHECK(!s.pulse());
        });
    }
    for (const auto& c : slider_drag_cases) {
        open(c.slider_height > c.slider_width, [&](Screen& s, const char* name) {
            track_geometry(s, c, slider(s, name));
            const auto& request = slider_drag_calls[c.first_call + c.call_count - 1];
            OA_CHECK(request.called == slider_drag_calls_request);
            const auto expected = request.arguments[1].offset;
            s.press(c.sbutton_x + 1, c.sbutton_y + 1);
            OA_CHECK(control(s, "sbutton", Kind::scroll_button).state == 1);
            OA_CHECK(slider(s, name).value == c.slider_value);
            for (int i = 0; i < 35; ++i)
                OA_CHECK(!s.pulse());
            s.move(c.msg_x, c.msg_y);
            OA_CHECK(slider(s, name).value == expected);
            s.release(0, 0);
            OA_CHECK(control(s, "sbutton", Kind::scroll_button).state == 2);
            OA_CHECK(slider(s, name).value == expected);
        });
    }
    for (const auto& c : track_hold_cases) {
        Options prefs;
        Screen music(store, prefs, {});
        tab(music, "Music", "musicoptions");
        // Start on the track, then move the held pointer onto or just past the thumb.
        music.press(283, 223);
        music.move(c.slider_press_x, c.slider_press_y);
        for (int i = 0; i < c.slider_count; ++i)
            OA_CHECK(!music.pulse());
        const auto bar = slider(music, "MusicVolume");
        track_geometry(music, c, bar);
        OA_CHECK(bar.state == c.slider_state);
        if (c.call_count) {
            const auto& last = track_hold_calls[c.first_call + c.call_count - 1];
            const bool requested = last.called == track_hold_calls_request;
            OA_CHECK(music.pulse() == requested);
            const auto expected = requested ? last.arguments[1].offset : c.slider_value;
            OA_CHECK(slider(music, "MusicVolume").value == expected);
        } else {
            OA_CHECK(!music.pulse());
            OA_CHECK(slider(music, "MusicVolume").value == c.slider_value);
            OA_CHECK(c.change_count == 1);
            const auto next = track_hold_changes[c.first_change].value;
            OA_CHECK(music.pulse() == (next > c.slider_delay));
            OA_CHECK(label(music, "MusicVolumeVal") == "48");
        }
        music.release(c.slider_press_x, c.slider_press_y);
        OA_CHECK(!music.pulse());
    }
    Options prefs;
    Screen music(store, prefs, {});
    tab(music, "Music", "musicoptions");
    music.arrow(false);
    OA_CHECK(label(music, "MusicVolumeVal") == "50");
    music.press(283, 223);
    music.move(1, 1);
    OA_CHECK(slider(music, "MusicVolume").state == 2);
    for (int i = 0; i < 35; ++i)
        OA_CHECK(!music.pulse());
    music.move(398, 223);
    OA_CHECK(label(music, "MusicVolumeVal") == "49");
    OA_CHECK(slider(music, "MusicVolume").state == 1);
    for (int i = 0; i < 31; ++i)
        OA_CHECK(!music.pulse());
    OA_CHECK(music.pulse());
    OA_CHECK(label(music, "MusicVolumeVal") == "50");
    OA_CHECK(music.pulse());
    OA_CHECK(label(music, "MusicVolumeVal") == "51");
    music.move(342, 223);
    OA_CHECK(!music.pulse());
    music.release(283, 223);
    OA_CHECK(label(music, "MusicVolumeVal") == "51");
    music.arrow(false);
    OA_CHECK(label(music, "MusicVolumeVal") == "50");
    music.arrow(true);
    OA_CHECK(label(music, "MusicVolumeVal") == "51");
    // A track release keeps the repeat count. A scroll-button release clears it.
    music.press(268, 223);
    OA_CHECK(label(music, "MusicVolumeVal") == "50");
    OA_CHECK(music.pulse());
    music.release(268, 223);
    OA_CHECK(label(music, "MusicVolumeVal") == "49");
    music.press(414, 223);
    OA_CHECK(label(music, "MusicVolumeVal") == "50");
    for (int i = 0; i < 30; ++i)
        OA_CHECK(!music.pulse());
    OA_CHECK(music.pulse());
    music.release(414, 223);
    OA_CHECK(label(music, "MusicVolumeVal") == "51");
    OA_CHECK(!music.pulse());
}

void adjust(Screen& s, std::string_view name, int initial, int maximum) {
    OA_CHECK(slider(s, name).step == 1);
    auto bar = slider(s, name);
    OA_CHECK(bar.value == initial);
    OA_CHECK(bar.maximum == maximum);
    int y = bar.y + bar.height / 2;
    click(s, bar.x + 5, y);
    OA_CHECK(slider(s, name).value == initial - 1);
    click(s, bar.x + bar.width - 5, y);
    OA_CHECK(slider(s, name).value == initial);
    click(s, bar.x + 20, y);
    OA_CHECK(slider(s, name).value == initial - 1);
    for (auto& w : s.drawing().children) {
        if (w.name.text == "sbutton" && w.y <= y && w.y + w.height > y) {
            s.press(w.x + 2, y);
            s.move(bar.x + bar.width, y);
            s.release(bar.x + bar.width, y);
            break;
        }
    }
    OA_CHECK(slider(s, name).value == maximum);
}

void navigate(const AssetStore& store) {
    Options prefs;
    Screen s(store, prefs, {});
    OA_CHECK(s.page() == "interfaceoptions");
    passive(s, 45);
    OA_CHECK(label(s, "GameSpeedVal") == "0");
    adjust(s, "GameSpeed", 10, 20);
    adjust(s, "ScrollSpeed", 31, 63);
    adjust(s, "TextDelay", 10, 20);
    adjust(s, "TextLines", 10, 20);
    toggle(s, "ShowChat", 4, 3);
    toggle(s, "Interface", 3, 4);
    click(s, "SetDefaults");
    OA_CHECK(slider(s, "GameSpeed").value == 10);
    OA_CHECK(slider(s, "ScrollSpeed").value == 31);
    OA_CHECK(slider(s, "TextDelay").value == 10);
    OA_CHECK(slider(s, "TextLines").value == 10);
    toggle(s, "ShowChat", 4, 3);
    tab(s, "Music", "musicoptions");
    passive(s, 22);
    adjust(s, "MusicVolume", 50, 100);
    toggle(s, "MusicOn", 4, 3);
    OA_CHECK(slider(s, "MusicVolume").state == 0);
    click(s, "decbutton", Kind::scroll_button);
    OA_CHECK(slider(s, "MusicVolume").value == 100);
    click(s, "SetDefaults");
    OA_CHECK(slider(s, "MusicVolume").value == 50);
    tab(s, "Sound", "soundoptions");
    passive(s, 25);
    adjust(s, "SoundVolume", 50, 100);
    toggle(s, "UnitSounds", 4, 3);
    toggle(s, "SoundOn", 4, 3);
    OA_CHECK(control(s, "UnitSounds", Kind::check_box).state == 0);
    OA_CHECK(slider(s, "SoundVolume").state == 0);
    click(s, "SetDefaults");
    OA_CHECK(slider(s, "SoundVolume").value == 50);
    tab(s, "Interface", "interfaceoptions");
    OA_CHECK(control(s, "ShowChat", Kind::check_box).state == 3);
    s.press(139, 369);
    s.move(0, 0);
    s.release(0, 0);
    OA_CHECK(!s.closed());
    click(s, "Cancel");
    OA_CHECK(s.closed() && !s.accepted());
    OA_CHECK(!prefs.stored_dword("InterfaceOptions", "ChatLevel"));
}

void pool_bounds() {
    auto pool = std::make_unique<opt::ControlPool>();
    OA_CHECK(pool->ref(nullptr) == 0);
    const auto first = pool->make<uint8_t>();
    pool->get<uint8_t>(first) = 7;
    const auto next = pool->make<uint32_t>();
    OA_CHECK(next > first && next % alignof(std::max_align_t) == 0);
    OA_CHECK(pool->ref(&pool->get<uint32_t>(next)) == next);
    OA_CHECK(pool->get<uint8_t>(first) == 7);
    for (uint32_t invalid : {0u, next + 1, pool->used, pool->used + 1}) {
        try {
            (void)pool->get<uint32_t>(invalid);
            OA_CHECK(false);
        } catch (const std::runtime_error& error) {
            OA_CHECK(std::string_view(error.what()) == "Invalid options control.");
        }
    }
    // A complete panel file fits beside its controls. The last byte is usable.
    constexpr uint32_t end = 2097152;
    auto aligned = pool->take(0);
    OA_CHECK(pool->take(end - aligned) == aligned);
    OA_CHECK(pool->get<uint8_t>(end - 1) == 0);
    try {
        (void)pool->take(1);
        OA_CHECK(false);
    } catch (const std::runtime_error& error) {
        OA_CHECK(std::string_view(error.what()) == "Options screen too large.");
    }
}

/// The size is the host's to keep. The page hands over the one the player
/// chose, and nothing when the player chose none.
void only_a_choice_is_a_size(const AssetStore& store) {
    Options prefs;
    const auto stored = [&] {
        return prefs.stored_dword("VisualOptions", "InGameScreenWidth") ||
               prefs.stored_dword("VisualOptions", "InGameScreenHeight");
    };
    const auto opened = [&](Screen& screen) {
        tab(screen, "Visual", "visualoptions");
        OA_CHECK(label(screen, "ScreenSizeVal") == "1024x768");
        OA_CHECK(!screen.chosen_size());
    };
    const opt::ScreenSizes sizes{five_sizes, {1024, 768}};
    Screen untouched(store, prefs, sizes);
    opened(untouched);
    click(untouched, "Ok");
    OA_CHECK(untouched.accepted() && !untouched.chosen_size() && !stored());

    // The Defaults button of another page is no choice of a size.
    Screen interface(store, prefs, sizes);
    click(interface, "SetDefaults");
    click(interface, "Ok");
    OA_CHECK(interface.accepted() && !interface.chosen_size());

    Screen moved(store, prefs, sizes);
    opened(moved);
    click(moved, "incbutton", Kind::scroll_button);
    OA_CHECK(label(moved, "ScreenSizeVal") == "1280x1024" && moved.chosen_size());
    // Defaults after the slider is the later choice.
    click(moved, "SetDefaults");
    OA_CHECK(label(moved, "ScreenSizeVal") == "640x480");
    click(moved, "Ok");
    OA_CHECK(moved.accepted() && !stored());
    OA_CHECK((moved.chosen_size() == opt::Size{640, 480}));

    Screen defaults(store, prefs, sizes);
    opened(defaults);
    click(defaults, "SetDefaults");
    click(defaults, "Ok");
    OA_CHECK((defaults.chosen_size() == opt::Size{640, 480}));
}

enum CursorButtonBuffer : int8_t {
    cursor_button_box,
    cursor_button_note,
    cursor_button_control,
    cursor_button_label
};

struct CursorButtonCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref notice{};
    uint8_t box_close{};
    oa::test::Ref note_source{};
    oa::test::Ref control_title{};
    uint8_t label_text[12]{};
    /// Index into cursor_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cursor_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CursorButtonCalled : uint8_t { cursor_button_calls_result };

inline const auto& cursor_button_cases = reference_file.cases<CursorButtonCase, 2>("cursor_button");
inline const auto& cursor_button_changes = reference_file.changes<2>("cursor_button");
inline const auto& cursor_button_calls =
    reference_file.calls<CursorButtonCalled, 1, 2>("cursor_button");

enum CursorKeyBuffer : int8_t {
    cursor_key_box,
    cursor_key_event,
    cursor_key_ok_button,
    cursor_key_cancel_button,
    cursor_key_yes_button,
    cursor_key_no_button,
    cursor_key_ok_label,
    cursor_key_cancel_label,
    cursor_key_yes_label,
    cursor_key_no_label,
    cursor_key_names
};

struct CursorKeyCase {
    const char* name{};
    oa::test::Ref box_ref{};
    oa::test::Ref event_ref{};
    uint8_t box_close{};
    oa::test::Ref box_enter_characters{};
    int32_t box_enter_length{};
    oa::test::Ref box_escape_characters{};
    int32_t box_escape_length{};
    uint8_t box_kept{};
    uint32_t event_code{};
    uint8_t result{};
    /// Index into cursor_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cursor_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CursorKeyCalled : uint8_t {
    cursor_key_calls_press_child,
    cursor_key_calls_find,
    cursor_key_calls_lookup,
    cursor_key_calls_answer
};

inline const auto& cursor_key_cases = reference_file.cases<CursorKeyCase, 10>("cursor_key");
inline const auto& cursor_key_changes = reference_file.changes<6>("cursor_key");
inline const auto& cursor_key_calls = reference_file.calls<CursorKeyCalled, 3, 80>("cursor_key");

/// The Visual page and the prompt both have Ok and Cancel buttons.
/// Only children of the topmost dialog may answer the question.
Widget prompt_button(const Screen& screen, std::string_view name) {
    auto page = screen.drawing();
    bool prompt_open = false;
    for (const auto& w : page.children) {
        if (w.name.text == "OKCancel") {
            OA_CHECK(w.x == 77 && w.y == 135 && w.width == 486 && w.height == 210);
            prompt_open = true;
        } else if (prompt_open && w.name.text == name && w.kind == Kind::button)
            return w;
    }
    throw std::runtime_error("Missing cursor confirmation button.");
}

void check_prompt(const AssetStore& store, const Options& prefs, const Screen& s) {
    namespace languages = oa::kingdoms::data::languages;
    languages::TranslationTable table{};
    const auto language = prefs.language();
    OA_CHECK(languages::load_translation_table(&table, store, language.c_str()));
    const auto caption = label(s, "Message");
    OA_CHECK(caption == languages::translate(&table, "CONFIRM_HARDWARE_CURSOR"));
    OA_CHECK(caption != "CONFIRM_HARDWARE_CURSOR");
    if (language == "English")
        OA_CHECK(caption.find("press ESC to undo this change") != std::string::npos);
    languages::translation_table_free(&table);
    OA_CHECK(s.page() == "okcancel" && s.hardware_cursor() && !s.closed());
    const auto ok = prompt_button(s, "Ok");
    const auto cancel = prompt_button(s, "Cancel");
    OA_CHECK(ok.x == 482 && ok.y == 282 && ok.width == 39 && ok.height == 52);
    OA_CHECK(cancel.x == 121 && cancel.y == 282 && cancel.width == 38 && cancel.height == 53);
    const auto message = control(s, "Message", Kind::static_widget);
    OA_CHECK(message.x == 123 && message.y == 172);
    // The question is longer than its line in every language, so it wraps.
    constexpr int32_t wrapped = 0x10;
    OA_CHECK(message.texts.at(static_cast<std::size_t>(message.state)).alignment == wrapped);
}

void check_answer(Screen& s, Options& prefs, int64_t result) {
    OA_CHECK(!s.closed() && s.page() == "visualoptions");
    for (const auto& item : s.drawing().children)
        OA_CHECK(item.name.text != "OKCancel" && item.name.text != "Message");
    OA_CHECK(s.hardware_cursor() == (result == 1));
    OA_CHECK(control(s, "HardwareCursor", Kind::check_box).state == (result == 1 ? 4 : 3));
    OA_CHECK(control(s, "ShowDamage", Kind::check_box).state == 4);
    OA_CHECK(!prefs.stored_dword("RendererOptions", "UseHardwareCursor"));
    s.key(13);
    OA_CHECK(s.closed() && s.accepted());
    OA_CHECK(prefs.dword("RendererOptions", "UseHardwareCursor", 2) == (result == 1 ? 1u : 0u));
    OA_CHECK(prefs.dword("VisualOptions", "DisplayDamageBars", 0) == 1);
}

void prompt(const AssetStore& store) {
    using oa::kingdoms::KingdomsWindow;
    for (const auto& c : cursor_button_cases) {
        Options prefs;
        Screen screen(store, prefs, {});
        tab(screen, "Visual", "visualoptions");
        toggle(screen, "ShowDamage", 3, 4);
        toggle(screen, "HardwareCursor", 3, 4);
        check_prompt(store, prefs, screen);
        click(screen, "Cancel");
        screen.finish(false);
        screen.arrow(true);
        OA_CHECK(label(screen, "ScreenSizeVal") == "Desktop");
        check_prompt(store, prefs, screen);
        click(screen, prompt_button(screen, reinterpret_cast<const char*>(c.label_text)));
        OA_CHECK(c.change_count == 1 && c.call_count == 1);
        const auto& close = cursor_button_changes[c.first_change];
        OA_CHECK(
            close.buffer == cursor_button_box && close.offset == offsetof(KingdomsWindow, close)
        );
        OA_CHECK((screen.page() == "visualoptions") == (close.value != 0));
        check_answer(screen, prefs, cursor_button_calls[c.first_call].arguments[0].offset);
    }
    for (const auto& c : cursor_key_cases) {
        Options prefs;
        const std::string name(c.name);
        prefs.set_text("InterfaceOptions", "Language", name.substr(0, name.find(' ')));
        Screen s(store, prefs, {});
        tab(s, "Visual", "visualoptions");
        toggle(s, "ShowDamage", 3, 4);
        toggle(s, "HardwareCursor", 3, 4);
        check_prompt(store, prefs, s);
        s.key(static_cast<int32_t>(c.event_code));
        const auto& last = cursor_key_calls[c.first_call + c.call_count - 1];
        if (last.called == cursor_key_calls_answer) {
            OA_CHECK(c.change_count == 1);
            const auto& close = cursor_key_changes[c.first_change];
            OA_CHECK(
                close.buffer == cursor_key_box && close.offset == offsetof(KingdomsWindow, close)
            );
            OA_CHECK((s.page() == "visualoptions") == (close.value != 0));
            check_answer(s, prefs, last.arguments[0].offset);
        } else {
            OA_CHECK(c.change_count == 0);
            if (last.called == cursor_key_calls_press_child) {
                OA_CHECK(last.arguments[0].buffer == cursor_key_cancel_button);
            } else {
                check_prompt(store, prefs, s);
                s.key(27);
            }
            // Escape takes the same named button path as a click on Cancel.
            const auto& cancel = cursor_button_cases[1];
            check_answer(s, prefs, cursor_button_calls[cancel.first_call].arguments[0].offset);
        }
    }

    Options prefs;
    Screen s(store, prefs, {});
    tab(s, "Visual", "visualoptions");
    toggle(s, "ShowDamage", 3, 4);
    toggle(s, "HardwareCursor", 3, 4);
    click(s, prompt_button(s, "Ok"));
    OA_CHECK(s.hardware_cursor());
    s.key(27);
    OA_CHECK(s.closed() && !s.accepted());
    OA_CHECK(!prefs.stored_dword("RendererOptions", "UseHardwareCursor"));
    OA_CHECK(!prefs.stored_dword("VisualOptions", "DisplayDamageBars"));
    Screen reopened(store, prefs, {});
    OA_CHECK(!reopened.hardware_cursor());
}

void chat_captions(const AssetStore& store) {
    namespace languages = oa::kingdoms::data::languages;
    for (const auto& language : {"English", "German", "French"}) {
        Options prefs;
        prefs.set_text("InterfaceOptions", "Language", language);
        prefs.set_dword("InterfaceOptions", "MaxTextLines", 0);
        languages::TranslationTable table{};
        OA_CHECK(languages::load_translation_table(&table, store, prefs.language().c_str()));
        const std::string off = languages::translate(&table, "IN-GAME_CHAT_OFF");
        languages::translation_table_free(&table);
        OA_CHECK(off != "IN-GAME_CHAT_OFF");
        Screen s(store, prefs, {});
        OA_CHECK(label(s, "TextLinesVal") == off);
        const auto bar = slider(s, "TextLines");
        click(s, bar.x + bar.width - 5, bar.y + bar.height / 2);
        OA_CHECK(label(s, "TextLinesVal") == "1");
        click(s, bar.x + 5, bar.y + bar.height / 2);
        OA_CHECK(label(s, "TextLinesVal") == off);
        tab(s, "Music", "musicoptions");
        tab(s, "Interface", "interfaceoptions");
        OA_CHECK(label(s, "TextLinesVal") == off);
    }
}

/// Dismissing the prompt frees its controls before the player asks again.
void repeat_prompt(const AssetStore& store) {
    Options prefs;
    Screen screen(store, prefs, {five_sizes});
    tab(screen, "Visual", "visualoptions");
    const auto box = control(screen, "HardwareCursor", Kind::check_box);
    for (int i = 0; i < 3000; ++i) {
        click(screen, box);
        OA_CHECK(screen.page() == "okcancel");
        screen.finish(true);
        OA_CHECK(screen.page() == "visualoptions" && !screen.hardware_cursor());
    }
    // An Escape press must leave no queued button when a slider releases.
    click(screen, "ScreenSizeSlider", Kind::slider);
    OA_CHECK(label(screen, "ScreenSizeVal") == "640x480");
    OA_CHECK(!screen.closed() && !screen.hardware_cursor());
}

Widget* named_widget(Widget& item, std::string_view name, Kind kind) {
    if (item.name.text == name && item.kind == kind)
        return &item;
    for (auto& child : item.children)
        if (auto* found = named_widget(child, name, kind))
            return found;
    return nullptr;
}

void invalid_panels(const AssetStore& store) {
    namespace gui = oa::formats::gui;
    const auto root = oa::test::make_scratch_directory("options-panels");
    const auto dir = root / "guis";
    std::filesystem::create_directories(dir);
    auto read = [&](const char* name) {
        const auto file = store.read(std::string("guis/") + name);
        return std::string(file.bytes.begin(), file.bytes.end());
    };
    const auto shell = read("Options.gui");
    const auto panel = read("InterfaceOptions.gui");
    auto open = [&](const std::string& contents,
                    const std::string& dialog,
                    std::string_view problem,
                    size_t captions = 0) {
        std::ofstream(dir / "Options.gui", std::ios::binary) << dialog;
        std::ofstream(dir / "InterfaceOptions.gui", std::ios::binary) << contents;
        AssetStore temporary(root);
        Options prefs;
        try {
            Screen screen(temporary, prefs, {});
            OA_CHECK(problem.empty());
            const auto value = control(screen, "GameSpeedVal", Kind::static_widget);
            if (captions)
                OA_CHECK(value.texts.size() == captions);
            OA_CHECK(label(screen, "GameSpeedVal") == "0");
        } catch (const std::runtime_error& error) {
            OA_CHECK(!problem.empty() && error.what() == problem);
        }
    };
    open("", shell, "Invalid options panel size.");
    open("bad", shell, "Invalid options screen.");
    open(panel, shell + " " + shell, "Invalid options screen.");
    auto padded = panel;
    padded.resize(1048576, ' ');
    open(padded, shell, "");
    open(padded + " ", shell, "Invalid options panel size.");
    auto document = gui::parse(panel);
    auto& page = document.value->roots.at(0);
    auto encode = [&] {
        std::string text;
        for (const auto& token : gui::tokens(*document.value))
            text += token + " ";
        return text;
    };
    const auto original = page;
    for (auto coordinate : {&page.x, &page.y}) {
        for (int value : {-8193, -8192, 8192, 8193}) {
            *coordinate = value;
            open(
                encode(), shell, value == -8193 || value == 8193 ? "Invalid options geometry." : ""
            );
        }
        page = original;
    }
    for (auto extent : {&page.width, &page.height}) {
        for (int value : {-1, 0, 8192, 8193}) {
            *extent = value;
            open(encode(), shell, value == -1 || value == 8193 ? "Invalid options geometry." : "");
        }
        page = original;
    }
    page.state_count = -1;
    open(encode(), shell, "Invalid options geometry.");
    page.state_count = 64;
    open(encode(), shell, "");
    page.state_count = 65;
    open(encode(), shell, "Invalid options geometry.");
    page = original;
    auto* speed = named_widget(page, "GameSpeed", Kind::slider);
    OA_CHECK(speed);
    if (speed) {
        // A square slider counts vertically. Both arrows here share the same row.
        speed->width = speed->height;
        open(encode(), shell, "Invalid options slider track.");
        ++speed->width;
        open(encode(), shell, "");
        for (auto& button : speed->children)
            if (button.name.text == "incbutton")
                button.x = speed->x + 25;
        open(encode(), shell, "");
        for (auto& button : speed->children)
            if (button.name.text == "incbutton")
                --button.x;
        open(encode(), shell, "Invalid options slider track.");
    }
    page = original;
    auto* it = named_widget(page, "GameSpeedVal", Kind::static_widget);
    OA_CHECK(it);
    if (it) {
        it->texts.clear();
        it->state = 0;
        open(encode(), shell, "", 1);
        it->state = 63;
        open(encode(), shell, "", 64);
        it->state = 64;
        open(encode(), shell, "Invalid option label state.");
    }
    // The display choices advance one mode at a time even when a theme
    // supplies a slider with a wider step.
    document = gui::parse(read("VisualOptions.gui"));
    auto* size = named_widget(document.value->roots.at(0), "ScreenSizeSlider", Kind::slider);
    OA_CHECK(size);
    if (size) {
        size->step = 2;
        std::ofstream(dir / "InterfaceOptions.gui", std::ios::binary) << panel;
        std::ofstream(dir / "VisualOptions.gui", std::ios::binary) << encode();
        AssetStore temporary(root);
        Options prefs;
        Screen screen(temporary, prefs, {five_sizes});
        tab(screen, "Visual", "visualoptions");
        OA_CHECK(slider(screen, "ScreenSizeSlider").step == 1);
        click(screen, "ScreenSizeSlider", Kind::slider);
        OA_CHECK(label(screen, "ScreenSizeVal") == "640x480");
    }
    std::filesystem::remove_all(root);
}

void visual(const AssetStore& store) {
    Options prefs;
    Screen s(store, prefs, {five_sizes});
    tab(s, "Visual", "visualoptions");
    passive(s, 37);
    for (const auto& w : s.drawing().children)
        OA_CHECK(w.name.text != "Filtering");
    OA_CHECK(label(s, "ScreenSizeVal") == "Desktop");
    for (auto expected : {"640x480", "800x600", "1024x768", "1280x1024", "1600x1200"}) {
        click(s, "incbutton", Kind::scroll_button);
        OA_CHECK(label(s, "ScreenSizeVal") == expected);
    }
    click(s, "decbutton", Kind::scroll_button);
    OA_CHECK(label(s, "ScreenSizeVal") == "1280x1024");
    click(s, "ScreenSizeSlider", Kind::slider);
    auto thumb = control(s, "sbutton", Kind::scroll_button);
    s.press(thumb.x + 1, thumb.y + 1);
    s.move(0, 0);
    s.release(0, 0);
    OA_CHECK(label(s, "ScreenSizeVal") == "Desktop");
    toggle(s, "ShowBlood", 4, 3);
    toggle(s, "ShowDamage", 3, 4);
    toggle(s, "Shading", 4, 3);
    toggle(s, "AntiAliasing", 4, 3);
    toggle(s, "Shadows", 4, 3);
    toggle(s, "HardwareCursor", 3, 4);
    click(s, prompt_button(s, "Cancel"));
    OA_CHECK(!s.hardware_cursor());
    click(s, "SetDefaults");
    OA_CHECK(label(s, "ScreenSizeVal") == "640x480");
    toggle(s, "HardwareCursor", 3, 4);
    click(s, prompt_button(s, "Ok"));
    toggle(s, "ShowDamage", 3, 4);
    click(s, "incbutton", Kind::scroll_button);
    OA_CHECK(!prefs.stored_dword("RendererOptions", "UseHardwareCursor"));
    click(s, "Ok");
    OA_CHECK(s.closed() && s.accepted() && s.hardware_cursor());
    OA_CHECK((s.chosen_size() == opt::Size{800, 600}));
    OA_CHECK(prefs.dword("VisualOptions", "DisplayDamageBars", 0) == 1);
    OA_CHECK(prefs.dword("RendererOptions", "UseHardwareCursor", 0) == 1);

    prefs.set_text("InterfaceOptions", "Language", "German");
    Screen custom(store, prefs, {five_sizes, {799, 600}});
    tab(custom, "Visual", "visualoptions");
    OA_CHECK(label(custom, "ScreenSizeVal") == "Custom");
    OA_CHECK(slider(custom, "ScreenSizeSlider").value == 0);
    OA_CHECK(slider(custom, "ScreenSizeSlider").maximum == 5);
    click(custom, "SetDefaults");
    OA_CHECK(control(custom, "ShowBlood", Kind::check_box).state == 3);
    custom.finish(true);
    OA_CHECK(custom.closed() && !custom.accepted());
}

void saved_choices(const AssetStore& store) {
    Options prefs;
    prefs.set_text("InterfaceOptions", "Language", "english");
    prefs.set_dword("InterfaceOptions", "MaxTextLines", 0);
    prefs.set_dword("InterfaceOptions", "ScrollSpeed", 64);
    prefs.set_dword("VisualOptions", "BiLinearFilter", 1);
    opt::ScreenSizes sizes{{{640, 480}, {800, 600}, {960, 720}, {1024, 768}}};
    Screen s(store, prefs, sizes);
    OA_CHECK(slider(s, "TextLines").value == 0);
    OA_CHECK(label(s, "TextLinesVal") == "Off");
    OA_CHECK(label(s, "ScrollSpeedVal") == "64");
    auto speed = slider(s, "GameSpeed");
    click(s, speed.x + speed.width - 4, speed.y + 4);
    OA_CHECK(label(s, "GameSpeedVal") == "1");
    auto chat = control(s, "ShowChat", Kind::check_box);
    s.move(chat.x + 3, chat.y + 3);
    OA_CHECK(label(s, "HelpText") == chat.help.text.text);
    toggle(s, "ShowChat", 4, 3);
    toggle(s, "Interface", 3, 4);
    tab(s, "Sound", "soundoptions");
    toggle(s, "UnitSounds", 4, 3);
    adjust(s, "SoundVolume", 50, 100);
    tab(s, "Music", "musicoptions");
    adjust(s, "MusicVolume", 50, 100);
    toggle(s, "MusicOn", 4, 3);
    tab(s, "Visual", "visualoptions");
    for (auto value : {"640x480", "800x600", "960x720", "1024x768", "1024x768"}) {
        click(s, "incbutton", Kind::scroll_button);
        OA_CHECK(label(s, "ScreenSizeVal") == value);
    }
    toggle(s, "ShowBlood", 4, 3);
    toggle(s, "AntiAliasing", 4, 3);
    toggle(s, "Shadows", 4, 3);
    toggle(s, "Shading", 4, 3);
    s.finish(false);
    OA_CHECK(s.closed() && s.accepted());
    OA_CHECK(prefs.dword("InterfaceOptions", "GameSpeed", 0) == 11);
    OA_CHECK(prefs.dword("InterfaceOptions", "ChatLevel", 1) == 0);
    OA_CHECK(prefs.dword("InterfaceOptions", "UseLeftClickIface", 1) == 0);
    OA_CHECK(prefs.dword("SoundOptions", "SpeechFXOn", 1) == 0);
    OA_CHECK(prefs.dword("SoundOptions", "SoundVolume", 0) == 64);
    OA_CHECK(prefs.dword("MusicOptions", "MusicVolume", 0) == 127);
    OA_CHECK(prefs.dword("MusicOptions", "MusicOn", 1) == 0);
    OA_CHECK(prefs.dword("VisualOptions", "AntiAlias", 1) == 0);
    OA_CHECK(prefs.dword("VisualOptions", "PixelSamplingRate", 1) == 0);
    OA_CHECK(prefs.dword("VisualOptions", "DrawShadows", 1) == 0);
    OA_CHECK(prefs.dword("VisualOptions", "DoShading", 1) == 0);
    OA_CHECK(prefs.dword("VisualOptions", "BiLinearFilter", 0) == 1);
    Options restored;
    restored.restore(prefs.preference_entries());
    sizes.shown = s.chosen_size().value_or(opt::Size{});
    Screen again(store, restored, sizes);
    OA_CHECK(label(again, "GameSpeedVal") == "1");
    tab(again, "Visual", "visualoptions");
    OA_CHECK(label(again, "ScreenSizeVal") == "1024x768");
    OA_CHECK(control(again, "AntiAliasing", Kind::check_box).state == 3);
}

void boundaries(AssetStore& store) {
    Options prefs;
    Screen s(store, prefs, {});
    auto cancel = control(s, "Cancel", Kind::button);
    s.press(cancel.x, cancel.y);
    s.move(cancel.x - 1, cancel.y);
    OA_CHECK(control(s, "Cancel", Kind::button).state == 2);
    s.move(cancel.x, cancel.y);
    OA_CHECK(control(s, "Cancel", Kind::button).state == 1);
    s.move(cancel.x + cancel.width - 1, cancel.y);
    OA_CHECK(control(s, "Cancel", Kind::button).state == 1);
    s.move(cancel.x + cancel.width, cancel.y);
    OA_CHECK(control(s, "Cancel", Kind::button).state == 2);
    s.move(cancel.x, cancel.y + cancel.height - 1);
    OA_CHECK(control(s, "Cancel", Kind::button).state == 1);
    s.move(cancel.x, cancel.y + cancel.height);
    OA_CHECK(control(s, "Cancel", Kind::button).state == 2);
    s.release(cancel.x + cancel.width, cancel.y);
    OA_CHECK(!s.closed());
    const auto music = control(s, "Music", Kind::radio_button);
    s.press(music.x + 2, music.y + 2);
    OA_CHECK(control(s, "Music", Kind::radio_button).state == 1);
    s.release(music.y + 2, music.x + 2);
    OA_CHECK(control(s, "Music", Kind::radio_button).state == 2);
    OA_CHECK(s.page() == "interfaceoptions");
    tab(s, "Visual", "visualoptions");
    OA_CHECK(control(s, "Visual", Kind::radio_button).state == 1);
    OA_CHECK(label(s, "ScreenSizeVal") == "Desktop");
    tab(s, "Music", "musicoptions");
    auto volume = slider(s, "MusicVolume");
    auto thumb = control(s, "sbutton", Kind::scroll_button);
    s.press(thumb.x + 1, thumb.y + 1);
    s.move(volume.x - 1, thumb.y + 1);
    s.release(volume.x - 1, thumb.y + 1);
    OA_CHECK(slider(s, "MusicVolume").value == 0);
    OA_CHECK(label(s, "MusicVolumeVal") == "0");
    const std::array<opt::Row, 1> one{{{"Map", "Unknown"}}};
    Screen info(store, one);
    OA_CHECK(control(info, "PanelPlacementGuide", Kind::group_box).y == 172);
    OA_CHECK(control(info, "Briefing", Kind::radio_button).state == 0);
    OA_CHECK(slider(info, "slider").state == 0);
    auto drawing = info.drawing();
    OA_CHECK(std::count_if(drawing.children.begin(), drawing.children.end(), [](const auto& w) {
                 return w.name.text == "Attribute";
             }) == 1);
    OA_CHECK(label(info, "Setting") == "Unknown");
}

/// Reads a whole visible column, including blank continuation labels.
std::vector<std::string> column(Screen& screen, std::string_view name) {
    std::vector<std::string> values;
    for (const auto& w : screen.drawing().children)
        if (w.name.text == name)
            values.push_back(w.texts.at(static_cast<size_t>(w.state)).text.text);
    return values;
}

void game_settings(AssetStore& store) {
    oa::kingdoms::KingdomsMatchSettings settings{};
    auto content = [&](bool single) {
        std::vector<opt::Row> rows;
        oa::kingdoms::ui::ingame_menus::settings_rows(
            settings,
            single,
            [] { return "Forest"; },
            [](const char* id) { return id; },
            [&](const char* name, const char* value) { rows.push_back({name, value}); }
        );
        return rows;
    };
    settings.unit_modulus = 500;
    settings.los_on = 1;
    Screen solo(store, content(true));
    OA_CHECK(
        (column(solo, "Attribute") ==
         std::vector<std::string>{"Line of Sight:", "Map Revealed:", "Map:", "Max Units:"})
    );
    OA_CHECK((column(solo, "Setting") == std::vector<std::string>{"On", "Yes", "Forest", "500"}));
    OA_CHECK(control(solo, "Briefing", Kind::radio_button).state == 0);
    click(solo, "Briefing", Kind::radio_button);
    OA_CHECK(solo.page() == "gamesettings" && !solo.closed());
    click(solo, "GameSettings", Kind::radio_button);
    OA_CHECK(column(solo, "Setting").size() == 4);
    solo.finish(false);
    OA_CHECK(solo.closed());
    settings.los_on = 0;
    settings.mapping_on = 1;
    Screen fixed(store, content(false));
    OA_CHECK(
        (column(fixed, "Attribute") == std::vector<std::string>{
                                           "Line of Sight:",
                                           "Map Revealed:",
                                           "Monarch Expendable:",
                                           "Start Locations:",
                                           "Map:",
                                           "Max Units:"
                                       })
    );
    OA_CHECK(
        (column(fixed, "Setting") ==
         std::vector<std::string>{"Off", "No", "Yes", "Fixed", "Forest", "500"})
    );
    settings.monarch_death = 1;
    settings.random_start_locations = 4;
    Screen random_start(store, content(false));
    OA_CHECK(
        (column(random_start, "Setting") ==
         std::vector<std::string>{"Off", "No", "No", "Random", "Forest", "500"})
    );
    settings.monarch_death = 256;
    Screen other(store, content(false), "German");
    OA_CHECK(column(other, "Attribute").size() == 5);
    OA_CHECK(column(other, "Attribute").at(1) == "Karte sichtbar:");
    OA_CHECK(column(other, "Attribute").at(2) == "Startpunkte:");
}

/// A battle's information opens on its briefing, and the two buttons change
/// between it and the settings. The text keeps every word on the lines it is
/// broken into.
void briefing(AssetStore& store) {
    const std::array<opt::Row, 1> rows{{{"Map:", "Forest"}}};
    using Lines = std::vector<std::string>;
    Screen chapter(store, rows, {}, "Hold the keep.\n\nSlay the monarch.\n");
    OA_CHECK(chapter.page() == "gameinfobriefing");
    OA_CHECK(control(chapter, "Briefing", Kind::radio_button).enabled);
    OA_CHECK((column(chapter, "BriefingText") == Lines{"Hold the keep.", "Slay the monarch."}));
    // Two lines leave nothing to scroll. The bar keeps both ends and its thumb, at rest.
    for (const char* part : {"incbutton", "decbutton", "sbutton"}) {
        const auto shown = control(chapter, part, Kind::scroll_button);
        OA_CHECK(shown.enabled && shown.state == 0);
    }
    click(chapter, "GameSettings", Kind::radio_button);
    OA_CHECK(chapter.page() == "gamesettings");
    OA_CHECK(column(chapter, "Setting") == Lines{"Forest"});
    OA_CHECK(column(chapter, "BriefingText").empty());
    click(chapter, "Briefing", Kind::radio_button);
    OA_CHECK(chapter.page() == "gameinfobriefing");
    OA_CHECK(column(chapter, "BriefingText").size() == 2);
    chapter.finish(true);
    OA_CHECK(chapter.closed());

    std::string orders = "Take";
    for (int i = 0; i < 40; ++i)
        orders += " the bridge and";
    Screen lengthy(store, rows, {}, orders);
    const auto shown = column(lengthy, "BriefingText");
    OA_CHECK(shown.size() > 1);
    std::string joined;
    for (const auto& line : shown)
        joined += (joined.empty() ? "" : " ") + line;
    OA_CHECK(orders.starts_with(joined));

    // A long name goes on in the row below, beside an empty label.
    const std::array<opt::Row, 2> named{
        {{"Map:", "The long way round the mountains"}, {"Max Units:", "200"}}
    };
    Screen wide(store, named);
    const auto values = column(wide, "Setting");
    OA_CHECK(values.size() == 3 && values[0] + " " + values[1] == named[0].right);
    OA_CHECK((column(wide, "Attribute") == Lines{"Map:", "", "Max Units:"}));

    // A battle without a briefing leaves the button dark.
    Screen skirmish(store, rows);
    OA_CHECK(skirmish.page() == "gamesettings");
    OA_CHECK(control(skirmish, "Briefing", Kind::radio_button).state == 0);
}

/// Each line of Game Information has the help of its column, the dark Briefing button
/// has its own, and the empty part of the list has none.
void information_help(AssetStore& store) {
    const std::array<opt::Row, 3> rows{
        {{"Line of Sight:", "On"}, {"Map:", "Forest"}, {"Max Units:", "200"}}
    };
    Screen s(store, rows);
    const auto help = [&](const Widget& w) {
        s.move(w.x + w.width / 2, w.y + w.height / 2);
        return label(s, "HelpText");
    };
    int lines = 0;
    for (const auto& w : s.drawing().children) {
        if (w.name.text != "Attribute" && w.name.text != "Setting")
            continue;
        ++lines;
        OA_CHECK(help(w) == (w.name.text == "Setting" ? "Setting" : "Game Attribute"));
    }
    OA_CHECK(lines == 6);
    OA_CHECK(help(control(s, "Briefing", Kind::radio_button)) == "Briefing");
    const auto list = control(s, "SettingsListbox", Kind::list_box);
    s.move(list.x + list.width / 4, list.y + list.height - 2);
    OA_CHECK(label(s, "HelpText") == list.help.text.text);
}

/// Checks the first line a list shows after each of some keys.
void walk_list(
    Screen& s, const char* column_name, std::initializer_list<std::pair<int32_t, const char*>> steps
) {
    for (const auto& [code, first] : steps) {
        s.key(code);
        OA_CHECK(label(s, column_name) == first);
    }
}

/// The keys of the two information pages. The first lines are those the original
/// Kingdoms shows after the same keys, with the installed key list on the page.
void list_keys(AssetStore& store) {
    constexpr auto keys = oa::kingdoms::ui::gui::toolkit_rules::keys();
    std::array<opt::Row, 12> rows;
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i] = {std::to_string(i), "value " + std::to_string(i)};
    const auto opened = [&] {
        auto screen = std::make_unique<Screen>(store, rows);
        click(*screen, "KeyBindings", Kind::radio_button);
        OA_CHECK(label(*screen, "Key") == "Tab");
        return screen;
    };
    {
        // The selection starts on the first line, and the list follows it out of sight.
        auto s = opened();
        for (int i = 0; i < 5; ++i)
            walk_list(*s, "Key", {{keys.down, "Tab"}});
        walk_list(*s, "Key", {{keys.down, "!"}, {keys.up, "!"}, {keys.end, "Ctrl-Y"}});
        OA_CHECK(column(*s, "Key").back() == "Ctrl-Shift-D");
        walk_list(*s, "Key", {{keys.page_up, "Ctrl-X"}});
        walk_list(*s, "Key", {{keys.home, "Tab"}, {keys.page_down, "0"}, {keys.home, "Tab"}});
        // Left and Right are no keys of the list, and do not move its slider either.
        walk_list(*s, "Key", {{keys.left, "Tab"}, {keys.right, "Tab"}});
        s->arrow(false);
        s->arrow(true);
        OA_CHECK(label(*s, "Key") == "Tab");
        // A press on a line selects nothing.
        click(*s, "KeyMapList", Kind::list_box);
        walk_list(*s, "Key", {{keys.down, "Tab"}, {keys.page_down, "1"}});
    }
    {
        // The arrow scrolls the lines alone: the next keys go on from the selection.
        auto s = opened();
        click(*s, "decbutton", Kind::scroll_button);
        OA_CHECK(label(*s, "Key") == "!");
        walk_list(*s, "Key", {{keys.down, "!"}, {keys.up, "Tab"}});
        s->arrow(true);
        s->arrow(false);
        OA_CHECK(label(*s, "Key") == "Tab");
        walk_list(*s, "Key", {{keys.page_down, "0"}, {keys.home, "Tab"}});
        click(*s, "GameSettings", Kind::radio_button);
        walk_list(*s, "Attribute", {{keys.down, "0"}, {keys.end, "6"}, {keys.home, "0"}});
    }
}

/// Moves over every part of a screen and checks that its help line never shows the names of
/// the keys, which the installed layouts keep as the help text of a screen itself.
/// @return how many different words the line showed
size_t no_key_names(Screen& s) {
    std::set<std::string> shown;
    constexpr int step = 6;
    for (int y = 2; y < 480; y += step)
        for (int x = 2; x < 640; x += step) {
            s.move(x, y);
            shown.insert(label(s, "HelpText"));
        }
    for (const auto& words : shown)
        if (words.find('#') != std::string::npos)
            std::cerr << s.page() << " shows " << words << '\n';
    OA_CHECK(std::ranges::none_of(shown, [](const std::string& words) {
        return words.find('#') != std::string::npos;
    }));
    return shown.size();
}

/// The bare ground of Options and of Game Information has no help.
void ground_has_no_help(AssetStore& store) {
    Options prefs;
    Screen s(store, prefs, {});
    for (const auto& [name, page] :
         {std::pair{"Interface", "interfaceoptions"},
          {"Sound", "soundoptions"},
          {"Music", "musicoptions"},
          {"Visual", "visualoptions"}}) {
        click(s, name, Kind::radio_button);
        OA_CHECK(s.page() == page);
        // OK, Cancel, the four pages, Default Settings and an empty line.
        OA_CHECK(no_key_names(s) >= 8);
        const auto ok = control(s, "Ok", Kind::button);
        s.move(ok.x + ok.width / 2, ok.y + ok.height / 2);
        OA_CHECK(label(s, "HelpText") == "OK");
        s.move(320, 80);
        OA_CHECK(label(s, "HelpText").empty());
    }
    const auto ok = control(s, "Ok", Kind::button);
    s.move(ok.x + ok.width / 2, ok.y + ok.height / 2);
    OA_CHECK(s.covers(320, 80) && label(s, "HelpText") == "OK");
    s.move(2, 2);
    OA_CHECK(!s.covers(2, 2) && label(s, "HelpText").empty());

    const std::array<opt::Row, 2> rows{{{"Line of Sight:", "On"}, {"Map:", "Forest"}}};
    Screen information(store, rows, "english", "Take the keep.");
    OA_CHECK(no_key_names(information) > 1);
}

void lists(AssetStore& store, bool keys) {
    std::array<opt::Row, 12> rows;
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i] = {std::to_string(i), "value " + std::to_string(i)};
    Screen s(store, rows);
    OA_CHECK(s.page() == "gamesettings");
    auto shell = s.drawing();
    OA_CHECK(std::count_if(shell.children.begin(), shell.children.end(), [](const auto& w) {
                 return w.name.text == "KeyBindings";
             }) == (keys ? 1 : 0));
    if (keys)
        click(s, "KeyBindings", Kind::radio_button);
    OA_CHECK(s.page() == (keys ? "keybindings" : "gamesettings"));
    auto left = keys ? "Key" : "Attribute";
    auto right = keys ? "Function" : "Setting";
    const auto first = label(s, left);
    OA_CHECK(!first.empty());
    if (keys) {
        OA_CHECK(first == "Tab");
        OA_CHECK(label(s, right) == "fsr");
    } else
        OA_CHECK(first == "0");
    // Six rows fit the panel. Only commands from the installed keys file appear.
    const int maximum = slider(s, "slider").maximum;
    if (keys)
        OA_CHECK(maximum == 96);
    else
        OA_CHECK(maximum == 6);
    click(s, keys ? "KeyMapList" : "SettingsListbox", Kind::list_box);
    click(s, left, Kind::static_widget);
    click(s, right, Kind::static_widget);
    click(s, "decbutton", Kind::scroll_button);
    OA_CHECK(label(s, left) != first);
    if (keys) {
        OA_CHECK(label(s, left) == "!");
        OA_CHECK(label(s, right) == "ToggleDamageBars");
    } else {
        OA_CHECK(label(s, left) == "1");
        OA_CHECK(label(s, right) == "value 1");
    }
    click(s, "incbutton", Kind::scroll_button);
    OA_CHECK(label(s, left) == first);
    click(s, "slider", Kind::slider);
    auto thumb = control(s, "sbutton", Kind::scroll_button);
    s.press(thumb.x + 2, thumb.y + 2);
    s.move(thumb.x, 480);
    s.release(thumb.x, 480);
    OA_CHECK(slider(s, "slider").value == 0);
    OA_CHECK(label(s, left) != first);
    if (keys) {
        auto inc = control(s, "incbutton", Kind::scroll_button);
        auto keys_shown = column(s, left);
        OA_CHECK(keys_shown.back() == "Ctrl-Shift-D");
        bool found = false;
        bool wrapped = false;
        bool monarch = false;
        for (int i = 0; i <= maximum; ++i) {
            keys_shown = column(s, left);
            for (const auto& name : keys_shown) {
                OA_CHECK(name != "CTRL_COMMA" && name != "CMD_COMMA");
                OA_CHECK(name != "Ctrl-," && name != "Cmd-,");
            }
            auto descriptions = column(s, right);
            if (keys_shown.front() == "Ctrl-A") {
                found = true;
                OA_CHECK(descriptions.front() == "SelectAllUnits");
            }
            if (keys_shown.front() == "o") {
                wrapped = true;
                OA_CHECK(descriptions.front() == "UnitCommand");
                OA_CHECK(keys_shown.at(1).empty() && descriptions.at(1) == "ToggleGateOpen");
            }
            if (keys_shown.front() == "Ctrl-M") {
                monarch = true;
                OA_CHECK(descriptions.front().starts_with("SelectUnits Monarch,"));
                OA_CHECK(keys_shown.at(1).empty() && descriptions.at(1) == "TrackUnit");
            }
            click(s, inc);
        }
        OA_CHECK(found && wrapped && monarch);
        OA_CHECK(label(s, left) == first);
        click(s, "GameSettings", Kind::radio_button);
        OA_CHECK(s.page() == "gamesettings");
        OA_CHECK(label(s, "Attribute") == "0");
    }
    if (keys)
        s.finish(true);
    else
        click(s, "Ok");
    OA_CHECK(s.closed());
}

/// The installed shell has no KeyBindings radio. Exercise the named event
/// with the Briefing radio renamed in a private test copy of that shell.
/// The panel, key commands, language files and font are the installed data.
void binding_route(AssetStore& store) {
    const auto root = oa::test::make_scratch_directory("options-information");
    auto copy = [&](const char* name) {
        const auto file = store.read(name, oa::LoosePolicy::prefer_loose);
        const auto path = root / name;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << std::string(file.bytes.begin(), file.bytes.end());
    };
    for (const char* name :
         {"guis/GameSettings.gui",
          "guis/KeyBindings.gui",
          "translate/customkeys.tdf",
          "translate/gui_text.tdf",
          "fonts/times new roman (100).gaf",
          "fonts/times new roman (100).tdf",
          "Keys.tdf"})
        copy(name);
    const auto file = store.read("guis/GameInformation.gui");
    std::string shell(file.bytes.begin(), file.bytes.end());
    OA_CHECK(shell.find("KeyBindings") == std::string::npos);
    shell.replace(shell.find("8 Briefing 2 3"), std::strlen("8 Briefing"), "11 KeyBindings");
    std::ofstream(root / "guis/GameInformation.gui", std::ios::binary) << shell;
    {
        AssetStore fixture(root);
        lists(fixture, true);
        list_keys(fixture);
        Screen german(fixture, std::span<const opt::Row>{}, "German");
        OA_CHECK(column(german, "Setting").empty());
        OA_CHECK(slider(german, "slider").state == 0);
        click(german, "KeyBindings", Kind::radio_button);
        auto down = control(german, "decbutton", Kind::scroll_button);
        const auto end = slider(german, "slider").maximum;
        for (int i = 0; i < end && label(german, "Key") != "LOWER_A"; ++i)
            click(german, down);
        OA_CHECK(label(german, "Key") == "LOWER_A");
        OA_CHECK(label(german, "Function") == "UnitCommand Angreifen");
    }
    const std::array<opt::Row, 2> pair{{{"A", "One"}, {"B", "Two"}}};
    {
        std::ofstream(root / "Keys.tdf") << "[CUSTOMKEYS]{LOWER_A=;}";
        AssetStore fixture(root);
        Screen empty(fixture, pair);
        click(empty, "KeyBindings", Kind::radio_button);
        OA_CHECK(column(empty, "Key").empty() && column(empty, "Function").empty());
        OA_CHECK(slider(empty, "slider").state == 0);
        click(empty, "GameSettings", Kind::radio_button);
        OA_CHECK(label(empty, "Setting") == "One");
    }
    for (const auto* invalid_file : {"", "[CUSTOMKEYS]{", static_cast<const char*>(nullptr)}) {
        if (invalid_file)
            std::ofstream(root / "Keys.tdf") << invalid_file;
        else
            std::filesystem::remove(root / "Keys.tdf");
        AssetStore fixture(root);
        Screen invalid(fixture, pair);
        bool rejected = false;
        try {
            click(invalid, "KeyBindings", Kind::radio_button);
        } catch (const std::runtime_error& error) {
            rejected = std::string_view(error.what()) == "Invalid Kingdoms key commands.";
        }
        OA_CHECK(rejected);
    }
    copy("gamedata/keys.tdf");
    {
        AssetStore fixture(root);
        Screen fallback(fixture, pair);
        click(fallback, "KeyBindings", Kind::radio_button);
        OA_CHECK(label(fallback, "Key") == "Tab");
    }
    const auto settings = store.read("guis/GameSettings.gui");
    // The list hides a row whose bottom touches the lower edge.
    for (const auto height : {0, 120, 121, 122}) {
        std::string panel(settings.bytes.begin(), settings.bytes.end());
        const auto row = panel.find("305 20 1");
        panel.replace(row + 4, 2, std::to_string(height));
        std::ofstream(root / "guis/GameSettings.gui", std::ios::binary) << panel;
        AssetStore fixture(root);
        try {
            Screen screen(fixture, pair);
            OA_CHECK(height == 120);
            OA_CHECK(column(screen, "Setting").size() == 1);
            OA_CHECK(slider(screen, "slider").maximum == 1);
            click(screen, "decbutton", Kind::scroll_button);
            OA_CHECK(label(screen, "Setting") == "Two");
        } catch (const std::runtime_error& error) {
            OA_CHECK(height != 120);
            OA_CHECK(std::string_view(error.what()) == "Invalid information row height.");
        }
    }
    std::filesystem::remove_all(root);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        AssetStore store(oa::test::require_kingdoms_game_directory("Kingdoms Options"));
        (void)store.discover(oa::kingdoms_discovery_plan());
        audio(store);
        control_sounds(store);
        navigate(store);
        slider_input(store);
        visual(store);
        prompt(store);
        repeat_prompt(store);
        chat_captions(store);
        invalid_panels(store);
        saved_choices(store);
        only_a_choice_is_a_size(store);
        boundaries(store);
        lists(store, false);
        game_settings(store);
        briefing(store);
        information_help(store);
        ground_has_no_help(store);
        binding_route(store);
    } else {
        defaults();
        visuals_of_a_battle();
        interface_of_a_battle();
        music_controls();
        pool_bounds();
    }
    return oa::test::check_exit_status();
}
