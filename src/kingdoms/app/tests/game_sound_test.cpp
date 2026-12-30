// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "game_sound.hpp"
#include "oa_screens_probe.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "sound_requests.hpp"

#include "oa/audio/sdl_music.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/hand_mixed_output.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace app = oa::kingdoms::app;
namespace audio = oa::audio;
using Kind = app::MenuEvent::Kind;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/game_sound_test.txt"
};

enum AcknowledgementBuffer : int8_t {
    acknowledgement_game,
    acknowledgement_root,
    acknowledgement_gate
};

struct AcknowledgementCase {
    int32_t index{};
    int32_t priority{};
    uint32_t repeat{};
    int32_t volume{};
    uint32_t game_device{};
    uint32_t game_first{};
    uint32_t game_sample{};
    uint32_t game_other{};
    uint32_t game_last{};
    oa::test::Ref root_gate{};
    oa::test::Ref root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into acknowledgement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AcknowledgementCalled : uint8_t { acknowledgement_calls_play };

inline const auto& acknowledgement_cases =
    reference_file.cases<AcknowledgementCase, 3>("acknowledgement");
inline const auto& acknowledgement_calls =
    reference_file.calls<AcknowledgementCalled, 6, 1>("acknowledgement");

enum GateImpactBuffer : int8_t {
    gate_impact_point,
    gate_impact_game,
    gate_impact_root,
    gate_impact_settings,
    gate_impact_gate,
    gate_impact_grid
};

struct GateImpactCase {
    int32_t index{};
    int32_t priority{};
    oa::test::Ref place{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    uint32_t game_sample{};
    int32_t game_left{};
    int32_t game_top{};
    uint32_t game_device{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_sight{};
    oa::test::Ref root_settings{};
    oa::test::Ref root_gate{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into gate_impact_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GateImpactCalled : uint8_t { gate_impact_calls_cell, gate_impact_calls_play };

inline const auto& gate_impact_cases = reference_file.cases<GateImpactCase, 1>("gate_impact");
inline const auto& gate_impact_calls = reference_file.calls<GateImpactCalled, 6, 2>("gate_impact");

enum ChapterCueBuffer : int8_t { chapter_cue_sound, chapter_cue_game };

struct ChapterCueCase {
    oa::test::Ref sound_ref{};
    uint32_t kind{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into chapter_cue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChapterCueCalled : uint8_t { chapter_cue_calls_play };

inline const auto& chapter_cue_cases = reference_file.cases<ChapterCueCase, 1>("chapter_cue");
inline const auto& chapter_cue_calls = reference_file.calls<ChapterCueCalled, 4, 1>("chapter_cue");

/// Check that the decoder advances.
void playing(app::GameSound& sound) {
    auto& music = sound.mixer.music;
    OA_CHECK(music.context && music.is_playing(music.context));
    if (!music.context)
        return;
    auto* device = static_cast<audio::SdlMusicDevice*>(music.context);
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (audio::sdl_music_device_position(device) <= 0 && std::chrono::steady_clock::now() < end)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    OA_CHECK(audio::sdl_music_device_position(device) > 0);
}

/// Waits until every effect has ended. The clicks of a test come within a few
/// milliseconds, so their sounds fill the eight voices, and the game refuses a
/// further sound of equal priority until one ends. A player's clicks have
/// ended before the next.
void settle(app::GameSound& sound) {
    const auto busy = [&] {
        sound.update();
        return std::ranges::any_of(sound.mixer.voices, [](const audio::Voice& voice) {
            return voice.buffer != audio::no_buffer;
        });
    };
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (busy() && std::chrono::steady_clock::now() < end)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    OA_CHECK(!busy());
}

/// The option pages, the game list and the game's message box are heard as
/// the main menu is: each press plays its control's sound once.
void menu_screens(const std::filesystem::path& folder, const std::filesystem::path& scratch) {
    Requests heard;
    app::Runtime run(quiet);
    oa::kingdoms::ui::screens_loadsave::SaveSession session;
    session.folder = scratch / "no-saves";
    session.accept = [](const auto&) {};
    run.saves = &session;
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.frame_limit = 100;
    run.preferences_file = scratch / "menus.conf";
    app::bind_lan(run);
    auto hooks = run.game_hooks();
    if (!hooks.create(&run) || !run.sound || !run.sound->mixer.device_open) {
        OA_CHECK(false);
        return;
    }
    heard.listen(run.sound->mixer);
    // These clicks come faster than their sounds end. Let the oldest give way,
    // so each request reaches the device.
    run.sound->mixer.voice_rules.drop_unless_lower_priority = false;
    const auto click = [&](int32_t x, int32_t y, const char* expected) {
        heard.requests.clear();
        for (auto kind : {Kind::move, Kind::press, Kind::release})
            run.cinema.input.push_back({kind, x, y});
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(hooks.step(&run));
        hooks.produce_frame(&run);
        if (expected) {
            OA_CHECK(heard.requests.size() == 1);
            OA_CHECK(!heard.requests.empty() && heard.requests.front().file == expected);
        }
    };
    constexpr auto button = "sounds\\menubutton.wav", cancel = "sounds\\cancel.wav";
    click(553, 434, nullptr);
    OA_CHECK(run.options_dialog);
    for (const int x : {284, 361, 434, 207})
        click(x, 138, button);
    click(140, 374, cancel);
    OA_CHECK(!run.options_dialog);
    click(500, 250, nullptr);
    OA_CHECK(run.oa_screens->screen_id() == "selectgame");
    click(76, 432, cancel);
    OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
    click(121, 298, nullptr);
    click(132, 420, nullptr);
    OA_CHECK(run.requester);
    for (const auto& w : run.message_box.root.children)
        if (w.name.text == "Ok") {
            click(w.x + w.width / 2, w.y + w.height / 2, "sounds\\ok.wav");
            break;
        }
    OA_CHECK(!run.requester);
    hooks.shutdown(&run);
}

/// Sound's entry in the section list, third under Controls, in the window's pixels.
constexpr int32_t sound_entry_x = 135;
constexpr int32_t sound_entry_y = 182;

/// Make the same sound adjustments on a running menu and on a muted start.
void sound_controls(const auto& click, const auto& key, int32_t raise_effects) {
    click(604, 36);
    click(sound_entry_x, sound_entry_y);
    key(app::menu_keys::tab, 1);
    key(app::menu_keys::right, raise_effects);
    key(app::menu_keys::tab, 1);
    key(app::menu_keys::left, 35);
    key(app::menu_keys::tab, 2);
    key(app::menu_keys::left, 1);
}

/// Use the installed menu, Play button and skirmish pointer route.
void play(
    const std::filesystem::path& folder,
    const std::filesystem::path& file,
    const AcknowledgementCase& test
) {
    if (!test.call_count) {
        oa::kingdoms::platform::Options options;
        options.set_dword("SoundOptions", "SoundVolume", static_cast<uint32_t>(test.gate_armed));
        options.set_flag("SoundOptions", "SoundMode", test.gate_mark != 0);
        options.set_dword("MusicOptions", "MusicVolume", 127);
        oa::platform::preferences::save(file, options.preference_entries());
    }
    Requests heard;
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.frame_limit = 100;
    run.seed = 7;
    run.preferences_file = file;
    auto hooks = run.game_hooks();
    if (!hooks.create(&run) || !run.sound || !run.sound->mixer.device_open) {
        OA_CHECK(false);
        return;
    }
    auto& sound = *run.sound;
    auto& mixer = sound.mixer;
    OA_CHECK(audio::sound_output().driver_name() == "dummy");
    OA_CHECK(sound.gate.armed == test.gate_armed && sound.gate.mark == test.gate_mark);
    OA_CHECK(audio::mixer_wave_out_volume(mixer) == (test.gate_armed ? 32768u : 0u));
    OA_CHECK(audio::mixer_music_line_volume(mixer) == (test.call_count ? 33025u : 65535u));
    OA_CHECK(sound.track() == "Music\\Track15.WAV");
    playing(sound);
    heard.listen(mixer);
    const auto step = [&] {
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(hooks.step(&run));
        hooks.produce_frame(&run);
    };
    const auto click = [&](int32_t x, int32_t y) {
        for (auto kind : {Kind::move, Kind::press, Kind::release})
            run.cinema.input.push_back({kind, x, y});
        step();
    };
    const auto check_king = [&](const AcknowledgementCase& expected) {
        if (!expected.call_count) {
            OA_CHECK(heard.requests.empty());
            return;
        }
        const auto& args = acknowledgement_calls[expected.first_call].arguments;
        heard.check(
            mixer,
            "sounds\\TONEARA.WAV",
            args[2].offset,
            args[3].offset,
            args[4].offset,
            args[5].offset != 0
        );
    };
    step();
    click(121, 298);
    if (!test.call_count)
        OA_CHECK(heard.requests.empty());
    else
        heard.check(mixer, "sounds\\skirmish.wav", 85, 4);
    // Hold a menu sample open regardless of how long this machine takes to load.
    const auto menu_sample = sound.load("menubutton");
    OA_CHECK(menu_sample != 0);
    OA_CHECK(sound.play(menu_sample, 85, 4, 64, 1));
    bool loading = false;
    run.ground.present_loading = [&](const auto&) {
        if (!loading)
            OA_CHECK(std::ranges::none_of(mixer.voices, [](const auto& voice) {
                return voice.buffer != audio::no_buffer;
            }));
        loading = true;
    };
    click(563, 432);
    step();
    OA_CHECK(loading);
    run.ground.present_loading = {};
    audio::mixer_release_sample(mixer, menu_sample);
    OA_CHECK(run.showing_battle);
    const auto track = sound.track();
    std::printf("Battle track %s\n", std::string(track).c_str());
    OA_CHECK(
        track == "Music\\Track1.WAV" || track == "Music\\Track3.WAV" ||
        track == "Music\\Track4.WAV" || track == "Music\\Track5.WAV"
    );
    playing(sound);
    heard.requests.clear();
    click(256, 185);
    check_king(test);
    step();
    const auto key = [&](int32_t code) {
        run.cinema.input.push_back({Kind::key, 0, 0, code});
        run.cinema.input.push_back({Kind::key_up, 0, 0, code});
        step();
    };
    key(app::menu_keys::enter);
    run.cinema.input.push_back({.kind = Kind::text, .text = "+MusicPlay 15"});
    step();
    key(app::menu_keys::enter);
    OA_CHECK(sound.track() == "Music\\Track15.WAV");
    playing(sound);
    const auto move = [&](int32_t x, const AcknowledgementCase& expected) {
        key('m');
        heard.requests.clear();
        click(x, 185);
        check_king(expected);
    };
    move(320, test);
    if (!test.call_count) {
        // Raise effects after either kind of silent start, then repeat the order.
        oa::ui::settings::ProfileSettings initial{};
        initial.current.effects_volume = 0;
        initial.current.music_volume = 127;
        quiet.settings = &initial;
        key(app::menu_keys::f1);
        click(76, 278);
        OA_CHECK(run.oa_screens->modal());
        // The battle menu's OA icon opens the shared sections. In Sound, Tab
        // lands on Sound effects.
        click(sound_entry_x, sound_entry_y);
        key(app::menu_keys::tab);
        for (int i = 0; i < 56; ++i) {
            run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::right});
            run.cinema.input.push_back({Kind::key_up, 0, 0, app::menu_keys::right});
        }
        step();
        click(518, 377);
        OA_CHECK(!run.oa_screens->modal() && sound.gate.armed == 56 && sound.gate.mark);
        quiet.settings = nullptr;
        key(app::menu_keys::escape);
        OA_CHECK(run.showing_battle);
        move(352, acknowledgement_cases[0]);
    }
    // Leave by the battle menu's Exit and Main Menu.
    key(app::menu_keys::f1);
    click(256, 204);
    click(256, 200);
    OA_CHECK(!run.showing_battle && sound.track() == "Music\\Track15.WAV");
    if (!test.call_count) {
        hooks.shutdown(&run);
        return;
    }
    const auto& impact = gate_impact_cases[0];
    const auto& cell = gate_impact_calls[impact.first_call].arguments;
    const auto& start = gate_impact_calls[impact.first_call + 1].arguments;
    // Both sound routes use fixed starts so the king receives the orders for slot 54.
    const app::MatchMove gate[]{
        {1, 54, 154, 164},
        {1280, 54, 154, 135},
        {1610, 54, 162, 131},
        {1770, 54, 162, 36},
        // The yard of the dungeon the Taros monarch is raising reaches the gate's
        // first row, and a gate ordered then is refused as blocked. This walk draws
        // him off to fight, and his unfinished dungeon is gone by tick 3400.
        // The king stays at the gate until tick 4050: left at tick 3950,
        // with 14965 of its 16145 health built, it is gone by tick 4200.
        {2810, 54, 151, 36},
        {3450,
         54,
         static_cast<int32_t>(cell[0].offset),
         static_cast<int32_t>(cell[1].offset),
         "ARANGATE"},
        // With the king gone from his side, he turns his fire on the gate.
        {4050, 54, 133, 36}
    };
    app::GroundPicture picture{};
    picture.moves = gate;
    app::BattleKeyboard keyboard{};
    std::optional<oa::kingdoms::present::surface::Frame> frame{std::in_place, 640, 480};
    std::string report;
    bool completed = false;
    heard.requests.clear();
    auto fixed = run.skirmish_rules;
    fixed.random_start_locations = 0;
    // This match runs in one call, faster than one sound lasts, and nothing
    // between its ticks collects the voices that have ended. The eight
    // voices of the duel would then refuse every later sound of equal
    // priority, which a match played at the game's speed never does. Let the
    // oldest give way for this match only, so each request reaches the device.
    const auto full_table = mixer.voice_rules;
    mixer.voice_rules.drop_unless_lower_priority = false;
    const auto problem = app::check_terrain(
        keyboard,
        *run.store,
        "Inner Circle",
        true,
        5200,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        false,
        &picture,
        nullptr,
        nullptr,
        nullptr,
        &sound,
        &fixed
    );
    mixer.voice_rules = full_table;
    if (!problem.empty())
        std::fprintf(stderr, "%s\n", problem.c_str());
    OA_CHECK(problem.empty() && completed);
    // The gate stands on the recorded cell, and it is the one that was hit.
    const auto raised = report.find(
        " ARANGATE #18 XYZ " + std::to_string(cell[0].offset << 20) + ",4128768," +
        std::to_string(cell[1].offset << 20) + " "
    );
    OA_CHECK(raised != std::string::npos);
    if (raised != std::string::npos) {
        const auto health = report.find(" health ", raised);
        OA_CHECK(health != std::string::npos && std::stoi(report.substr(health + 8)) < 16145);
    }
    // The camera stays at home. The attack on the gate is beyond its right edge.
    // The alarm belongs to the player, so it remains centred over the battle.
    const auto requested = [&](const char* file_name, int64_t level, int64_t pan) {
        return std::ranges::any_of(heard.requests, [&](const auto& request) {
            return request.file == file_name && request.level == level && request.pan == pan;
        });
    };
    OA_CHECK(requested("sounds\\fireston.WAV", start[2].offset, start[4].offset));
    OA_CHECK(requested("sounds\\AlarmAra.WAV", 127, 64));
    // The Taros monarch's three attacks all call for this swing.
    OA_CHECK(requested("sounds\\SWOOSH4.WAV", 64, 127));

    // Bring the Aramon sea town at (50,111) into sight.
    const app::MatchMove shore[]{{1, 54, 49, 111}};
    picture.moves = shore;
    frame.emplace(800, 600);
    heard.requests.clear();
    const auto coast = app::check_terrain(
        keyboard,
        *run.store,
        "Alchemist Glen",
        false,
        600,
        frame,
        report,
        completed,
        7,
        {},
        nullptr,
        false,
        &picture,
        nullptr,
        nullptr,
        nullptr,
        &sound,
        &fixed
    );
    std::printf("Coast %s %s\n", coast.c_str(), report.c_str());
    OA_CHECK(coast.empty() && completed);
    OA_CHECK(
        requested("sounds\\seatown1.WAV", 64, 64) || requested("sounds\\seatown2.WAV", 64, 64)
    );

    // Splendorous Wings opens with a mission sound.
    // Adjust sound in the installed menu without reopening the device.
    oa::ui::settings::ProfileSettings shown{};
    quiet.settings = &shown;
    const auto press_key = [&](int32_t code, int32_t count = 1) {
        for (int32_t i = 0; i < count; ++i) {
            run.cinema.input.push_back({Kind::key, 0, 0, code});
            run.cinema.input.push_back({Kind::key_up, 0, 0, code});
        }
    };
    const auto controls = [&] {
        sound_controls(
            [&](int x, int y) {
                click(x, y);
                OA_CHECK(run.oa_screens->modal());
            },
            press_key,
            24
        );
        step();
    };
    controls();
    click(454, 377);
    OA_CHECK(!run.oa_screens->modal());
    OA_CHECK(sound.gate.armed == 32 && sound.speech);
    OA_CHECK(audio::mixer_wave_out_volume(mixer) == 32768);
    OA_CHECK(audio::mixer_music_line_volume(mixer) == 33025);
    controls();
    const auto position = [&] {
        auto* device = static_cast<audio::SdlMusicDevice*>(mixer.music.context);
        return device ? audio::sdl_music_device_position(device) : 0;
    };
    playing(sound);
    const auto before = position();
    click(518, 377);
    OA_CHECK(!run.oa_screens->modal() && position() >= before);
    OA_CHECK(sound.gate.armed == 56 && !sound.speech);
    OA_CHECK(audio::mixer_wave_out_volume(mixer) == 57344);
    OA_CHECK(audio::mixer_music_line_volume(mixer) == 29 * 65535 / 127);
    const auto toggle_music = [&](int32_t direction) {
        click(604, 36);
        click(sound_entry_x, sound_entry_y);
        press_key(app::menu_keys::tab, 3);
        press_key(direction);
        click(518, 377);
    };
    toggle_music(app::menu_keys::left);
    OA_CHECK(sound.track().empty());
    toggle_music(app::menu_keys::right);
    playing(sound);
    quiet.settings = nullptr;
    settle(sound);

    run.progress[{"a", "book of darien.tdf"}] = 39;
    run.cinema.input.push_back({Kind::press, 320, 300});
    press_key(app::menu_keys::escape);
    step();
    click(199, 138);
    run.cinema.input.push_back({Kind::key, 0, 0, 'a'});
    run.cinema.input.push_back({Kind::key_up, 0, 0, 'a'});
    click(501, 374);
    heard.requests.clear();
    // The side's film takes the key that waits behind Play.
    for (auto kind : {Kind::move, Kind::press, Kind::release})
        run.cinema.input.push_back({kind, 562, 431});
    press_key('.');
    step();
    OA_CHECK(run.cinema.film == "Movies\\ARAMON.bik");
    OA_CHECK(run.battle && run.match_completed);
    run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::enter});
    step();
    OA_CHECK(run.showing_battle);
    const auto& cue = chapter_cue_cases[0];
    const auto& call = chapter_cue_calls[cue.first_call];
    heard.check(
        mixer,
        "sounds\\Monsara1.WAV",
        call.arguments[3].offset,
        call.arguments[1].offset,
        64,
        call.arguments[2].offset != 0
    );
    // Cancelling a chapter save goes back to the battle. Leaving for the
    // main menu releases the chapter instead of starting its sound again.
    key(app::menu_keys::f1);
    click(424, 204);
    OA_CHECK(run.chooser && run.showing_battle);
    key(app::menu_keys::escape);
    OA_CHECK(!run.chooser && run.showing_battle);
    key(app::menu_keys::f1);
    click(256, 204);
    click(256, 200);
    OA_CHECK(!run.battle && !run.story && !run.showing_battle);
    hooks.shutdown(&run);
}

/// A missing output reports the installed error and the device's reason.
void missing_device(const std::filesystem::path& folder, const std::filesystem::path& file) {
    namespace languages = oa::kingdoms::data::languages;
    OA_CHECK(SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "absent-device", SDL_HINT_OVERRIDE));
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.preferences_file = file;
    auto hooks = run.game_hooks();
    OA_CHECK(hooks.create(&run));
    OA_CHECK(SDL_ResetHint(SDL_HINT_AUDIO_DRIVER));
    OA_CHECK(run.sound && !run.sound->is_open());
    languages::TranslationTable words{};
    OA_CHECK(languages::load_translation_table(&words, *run.store, "english"));
    const app::OaScreensProbe probe{*run.oa_screens};
    OA_CHECK(probe.shows(languages::installed_wording(&words, "GENERIC_ERROR_TITLE")));
    OA_CHECK(probe.shows(languages::installed_wording(&words, "SOUND_INIT_ERROR_MESSAGE")));
    OA_CHECK(probe.shows("absent-device"));
    languages::translation_table_free(&words);
    hooks.shutdown(&run);
}

/// Mix the installed impact during a music pause and play a whole battle track.
void soundtrack(
    const std::filesystem::path& folder,
    const std::filesystem::path& file,
    oa::test::HandMixedOutput& output
) {
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = false;
    run.frame_limit = 20;
    run.skip_intro = true;
    run.preferences_file = file;
    auto hooks = run.game_hooks();
    if (!hooks.create(&run) || !run.sound) {
        OA_CHECK(false);
        return;
    }
    auto& sound = *run.sound;
    const auto focus = [&](SDL_EventType type) {
        SDL_Event event{};
        event.type = type;
        OA_CHECK(SDL_PushEvent(&event));
        OA_CHECK(hooks.receive_input(&run));
    };
    sound.pause(true);
    focus(SDL_EVENT_WINDOW_FOCUS_LOST);
    focus(SDL_EVENT_WINDOW_FOCUS_GAINED);
    const auto& impact = gate_impact_cases[0];
    const auto& args = gate_impact_calls[impact.first_call + 1].arguments;
    const auto sample = sound.load("fireston");
    OA_CHECK(sample != 0);
    OA_CHECK(sound.play(
        sample,
        static_cast<int32_t>(args[2].offset),
        static_cast<int32_t>(args[3].offset),
        static_cast<int32_t>(args[4].offset),
        static_cast<uint8_t>(args[5].offset)
    ));
    const auto effect = output.mix(audio::mixer_output_rate);
    bool left = false;
    bool right = false;
    for (size_t i = 0; i < effect.size(); i += 2) {
        left |= effect[i] != 0;
        right |= effect[i + 1] != 0;
    }
    OA_CHECK(!left && right);
    audio::mixer_release_sample(sound.mixer, sample);
    (void)output.mix(audio::mixer_release_frames);
    const auto silent = [](const auto& samples) {
        return std::ranges::all_of(samples, [](int16_t value) { return value == 0; });
    };
    OA_CHECK(silent(output.mix(4096)));
    sound.pause(false);
    const auto until = [&](auto done) {
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        do {
            const auto block = output.mix(4096);
            sound.update();
            if (done(block))
                return true;
            std::this_thread::yield();
        } while (std::chrono::steady_clock::now() < limit);
        return false;
    };
    OA_CHECK(until([&](const auto& block) { return !silent(block); }));
    OA_CHECK(sound.track() == "Music\\Track15.WAV");

    auto* device = static_cast<audio::SdlMusicDevice*>(sound.mixer.music.context);
    const auto position = [&] { return audio::sdl_music_device_position(device); };
    focus(SDL_EVENT_WINDOW_FOCUS_LOST);
    const double held = position();
    OA_CHECK(held > 0);
    (void)output.mix(audio::mixer_output_rate);
    OA_CHECK(position() == held);
    sound.pause(true);
    sound.pause(false);
    OA_CHECK(silent(output.mix(4096)));
    OA_CHECK(position() == held);
    focus(SDL_EVENT_WINDOW_FOCUS_GAINED);
    OA_CHECK(until([&](const auto& block) { return position() > held && !silent(block); }));

    oa::kingdoms::audio::music::MusicPlayer playlist{};
    playlist.count = 2;
    playlist.numbered = 1;
    playlist.numbers[0] = 1;
    playlist.numbers[1] = 3;
    sound.battle(playlist);
    const std::string first(sound.track());
    const std::string next =
        first == "Music\\Track1.WAV" ? "Music\\Track3.WAV" : "Music\\Track1.WAV";
    OA_CHECK(first == "Music\\Track1.WAV" || first == "Music\\Track3.WAV");
    OA_CHECK(until([&](const auto&) { return sound.track() != first; }));
    std::printf("Playlist %s to %s\n", first.c_str(), std::string(sound.track()).c_str());
    OA_CHECK(sound.track() == next);
    OA_CHECK(audio::mixer_music_line_volume(sound.mixer) == 33025);
    OA_CHECK(audio::mixer_wave_out_volume(sound.mixer) == 32768);
    OA_CHECK(until([&](const auto& block) { return !silent(block); }));
    hooks.shutdown(&run);
}

/// Settings and the Library play what the game's own Options screen plays: its
/// button on the menu as they open and for each press inside, its OK, and its
/// Cancel for every way out. Every press is recorded from the mix, and each
/// recording is, sample for sample, that of the game's own button, so it holds
/// the sound once. With the effects off nothing is heard.
void windows_sound_like_the_game(
    const std::filesystem::path& folder,
    const std::filesystem::path& file,
    oa::test::HandMixedOutput& output,
    bool effects
) {
    oa::kingdoms::platform::Options options;
    options.set_flag("SoundOptions", "SoundMode", effects);
    options.set_flag("MusicOptions", "MusicOn", false);
    oa::platform::preferences::save(file, options.preference_entries());
    // Settings shows the choices of that file, so a changed row does not start
    // the music.
    oa::ui::settings::ProfileSettings stored{};
    stored.current.music_enabled = false;
    if (!effects)
        stored.current.effects_volume = 0;
    quiet.settings = &stored;
    // The last run's sounds have died away.
    (void)output.mix(4096);
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.frame_limit = 1000;
    run.preferences_file = file;
    auto hooks = run.game_hooks();
    if (!hooks.create(&run) || !run.sound) {
        OA_CHECK(false);
        return;
    }
    using Mix = std::vector<int16_t>;
    const auto heard = [](const Mix& mix) {
        return std::ranges::any_of(mix, [](int16_t value) { return value != 0; });
    };
    const auto step = [&] {
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(hooks.step(&run));
        hooks.produce_frame(&run);
    };
    // What two seconds from a press hold. Every one of these sounds is shorter.
    const auto recorded = [&] {
        step();
        auto mix = output.mix(2 * audio::mixer_output_rate);
        step();
        OA_CHECK(!heard(output.mix(4096)));
        return mix;
    };
    const auto click = [&](int32_t x, int32_t y) {
        for (auto kind : {Kind::move, Kind::press, Kind::release})
            run.cinema.input.push_back({kind, x, y});
        return recorded();
    };
    const auto own = [&](const char* name) {
        for (const auto& control : run.options_dialog->drawing().children)
            if (control.name.text == name)
                return click(control.x + control.width / 2, control.y + control.height / 2);
        OA_CHECK(false);
        return Mix{};
    };
    const auto opening = click(553, 434);
    OA_CHECK(run.options_dialog != nullptr);
    const auto page = own("Music");
    const auto cancel = own("Cancel");
    OA_CHECK(!run.options_dialog);
    (void)click(553, 434);
    const auto accept = own("Ok");
    OA_CHECK(!run.options_dialog);
    for (const auto* one : {&opening, &page, &cancel, &accept})
        OA_CHECK(heard(*one) == effects);
    if (effects)
        OA_CHECK(cancel != accept && cancel != page && accept != page);

    const app::OaScreensProbe probe{*run.oa_screens};
    const auto press = [&](const char* name) {
        OA_CHECK(probe.press(name));
        return recorded();
    };
    const auto key = [&](int32_t code) {
        OA_CHECK(probe.key(code));
        return recorded();
    };
    const auto open = [&](int32_t x, const char* screen) {
        OA_CHECK(click(x, 36) == opening);
        OA_CHECK(run.oa_screens->screen_id() == screen);
    };
    const auto closed = [&] { OA_CHECK(!run.oa_screens->modal()); };

    // Settings: a section, a switch, a strip, a drop-down and its item.
    open(604, "oa_settings");
    OA_CHECK(press("settings.nav.graphics") == page);
    OA_CHECK(press("settings.vertical-sync") == page);
    OA_CHECK(press("settings.renderer") == page);
    OA_CHECK(press("settings.nav.user-interface") == page);
    OA_CHECK(press("settings.interface-size") == page);
    OA_CHECK(key(app::menu_keys::enter) == page);
    OA_CHECK(press("settings.cancel") == cancel);
    closed();
    open(604, "oa_settings");
    OA_CHECK(press("settings.close-x") == cancel);
    closed();
    open(604, "oa_settings");
    OA_CHECK(key(app::menu_keys::escape) == cancel);
    closed();
    open(604, "oa_settings");
    OA_CHECK(press("settings.ok") == accept);
    closed();

    // The Library: a tab, and its three ways out.
    open(544, "oa_library");
    OA_CHECK(press("library.tab.languages") == page);
    OA_CHECK(press("library.close") == cancel);
    closed();
    open(544, "oa_library");
    OA_CHECK(press("library.close-x") == cancel);
    closed();
    open(544, "oa_library");
    OA_CHECK(key(app::menu_keys::escape) == cancel);
    closed();
    quiet.settings = nullptr;
    hooks.shutdown(&run);
}

/// A muted launch can still save choices for the next start with sound.
void muted_start(const std::filesystem::path& folder, const std::filesystem::path& file) {
    namespace settings = oa::ui::settings;

    settings::ProfileSettings stored{};
    oa::kingdoms::platform::Options disabled;
    disabled.set_flag("SoundOptions", "SoundMode", false);
    disabled.set_dword("SoundOptions", "SoundVolume", 17);
    oa::platform::preferences::save(file, disabled.preference_entries());

    oa::test::QuietGameServices menu;
    menu.request.profile = &file;
    menu.settings = &stored;

    app::Launch launch;
    launch.folder = folder;
    launch.preferences_file = file;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.input_events = file.parent_path() / "sound.json";
    {
        std::ofstream events(launch.input_events);
        events << R"({"steps":[)";
        unsigned frame = 1;
        const auto click = [&](int x, int y) {
            if (frame > 1)
                events << ',';
            events << R"({"frame":)" << ++frame << R"(,"events":[{"kind":"pointer_move","x":)" << x
                   << R"(,"y":)" << y << R"(},{"kind":"button_down"},{"kind":"button_up"}]})";
        };
        const auto key = [&](int32_t code, int32_t count) {
            const int scan = code == app::menu_keys::tab     ? 43
                             : code == app::menu_keys::right ? 79
                                                             : 80;
            events << R"(,{"frame":)" << ++frame << R"(,"events":[)";
            for (int32_t i = 0; i < count; ++i) {
                if (i)
                    events << ',';
                events << R"({"kind":"key_down","scancode":)" << scan << R"(,"keycode":)" << code
                       << R"(},{"kind":"key_up","scancode":)" << scan << R"(,"keycode":)" << code
                       << '}';
            }
            events << "]}";
        };
        sound_controls(click, key, 56);
        click(518, 377);
        events << "]}";
        launch.frame_limit = frame + 1;
    }
    app::runtime_calls::share_game_options(menu, {});
    OA_CHECK(stored.current.effects_volume == 0);
    const int result = app::run(launch, menu);
    OA_CHECK(result == 0);
    OA_CHECK(!audio::sound_output().started());
    OA_CHECK(oa::platform::preferences::load(file) != disabled.preference_entries());
    {
        // Changing only music must keep effects disabled and retain their stored level.
        auto other = disabled.preference_entries();
        oa::ui::engine_settings::EngineSettings music_only;
        music_only.effects_volume = 0;
        music_only.music_enabled = false;
        app::runtime_calls::write_game_options(other, music_only);
        oa::kingdoms::platform::Options saved;
        saved.restore(other);
        OA_CHECK(!saved.flag("MusicOptions", "MusicOn", true));
        OA_CHECK(!saved.flag("SoundOptions", "SoundMode", true));
        OA_CHECK(saved.clamped_dword("SoundOptions", "SoundVolume", 0, 64, 32) == 17);
    }

    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.preferences_file = file;
    auto hooks = run.game_hooks();
    OA_CHECK(hooks.create(&run));
    OA_CHECK(
        run.sound && !run.sound->speech && run.sound->gate.mark && run.sound->gate.armed == 56
    );
    OA_CHECK(run.sound && audio::mixer_music_line_volume(run.sound->mixer) == 14964);
    hooks.shutdown(&run);
}

/// Load a saved effects level with music and unit speech switched off.
void levels(const std::filesystem::path& folder, const std::filesystem::path& file) {
    oa::kingdoms::platform::Options options;
    options.set_dword("SoundOptions", "SoundVolume", 17);
    options.set_flag("SoundOptions", "SpeechFXOn", false);
    options.set_flag("MusicOptions", "MusicOn", false);
    oa::platform::preferences::save(file, options.preference_entries());
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.preferences_file = file;
    auto hooks = run.game_hooks();
    OA_CHECK(hooks.create(&run));
    OA_CHECK(run.sound && run.sound->track().empty());
    OA_CHECK(run.sound && !run.sound->speech);
    OA_CHECK(run.sound && audio::mixer_wave_out_volume(run.sound->mixer) == 17408);
    hooks.shutdown(&run);
}

/// French speech opens one file from sounds-french and one the folder lacks from sounds.
void french_speech(const std::filesystem::path& folder) {
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.interface_language = "french";
    auto hooks = run.game_hooks();
    if (!hooks.create(&run) || !run.sound) {
        OA_CHECK(false);
        return;
    }

    struct Capture {
        audio::AudioFiles files{};
        std::vector<std::string> paths{};
    };

    static Capture* active = nullptr;
    Capture capture;
    capture.files = run.sound->mixer.files;
    active = &capture;
    run.sound->mixer.files.load = [](void* context, const char* path, std::vector<uint8_t>* bytes) {
        active->paths.emplace_back(path);
        return active->files.load(context, path, bytes);
    };
    const auto local = run.sound->load("ARAGRENMOV1");
    const auto fallback = run.sound->load("Monsara1");
    active = nullptr;
    OA_CHECK(local != 0);
    OA_CHECK(fallback != 0);
    OA_CHECK(capture.paths.size() == 2);
    if (capture.paths.size() == 2) {
        OA_CHECK(capture.paths[0] == "sounds-french\\ARAGRENMOV1.WAV");
        OA_CHECK(capture.paths[1] == "sounds\\Monsara1.WAV");
        std::printf(
            "French speech: %s then %s\n", capture.paths[0].c_str(), capture.paths[1].c_str()
        );
    }
    hooks.shutdown(&run);
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("Kingdoms playback");
    const auto scratch = oa::test::make_scratch_directory("kingdoms-sound");
    const auto file = scratch / "preferences.conf";
    missing_device(folder, file);
    french_speech(folder);
    oa::test::HandMixedOutput output;
    audio::set_sound_output(&output);
    soundtrack(folder, file, output);
    windows_sound_like_the_game(folder, scratch / "windows.conf", output, true);
    windows_sound_like_the_game(folder, scratch / "silent.conf", output, false);
    OA_CHECK(output.mixer.stream_count() == 0);
    audio::set_sound_output(nullptr);
    menu_screens(folder, scratch);
    for (const auto& test : acknowledgement_cases)
        play(folder, file, test);
    levels(folder, file);
    muted_start(folder, scratch / "muted.conf");
    std::filesystem::remove_all(scratch);
    return oa::test::check_exit_status();
}
