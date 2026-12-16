// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opens the device, plays a sound at a map position, and loads a wave
// through the handler. Expected levels are literals.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/audio/sound_keys.hpp"
#include "oa/audio/mixer.hpp"

#include "oa/test/check.hpp"

#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::audio::sound::PlaybackHooks;
using oa::kingdoms::audio::sound::PlaybackState;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::audio::sound::SoundGate;
using oa::kingdoms::audio::sound::SoundPlace;
using oa::kingdoms::audio::sound::ViewCells;
using oa::kingdoms::audio::sound::audio_play_positional;
using oa::kingdoms::audio::sound::audio_report_init_failure;
using oa::kingdoms::audio::sound::load_handler_wave;
using oa::kingdoms::audio::sound::play_named_at;
using oa::kingdoms::audio::sound::whole_cell;

struct Stage {
    int opens{};
    uint32_t rate{};
    uint16_t bits{};
    uint16_t channels{};
    uint32_t window{};
    int32_t open_result{1};
    int music{};
    std::vector<std::string> lookups;
    char lookup_buffer[sizeof("Cannot start sound. ")]{};
    const char* error{"driver"};
    int notices{};
    std::string notice_title;
    std::string notice_body;
    std::vector<std::string> order;
    const PlaybackState* state{};
    uint8_t failed_at_first_lookup{};
    std::string searched;
    int32_t find_result{0xffff};
    int plays{};
    uint32_t sample{};
    int32_t volume{};
    int32_t priority{};
    int32_t pan{};
    uint8_t flag{0xff};
    int32_t play_result{9};
    int registers{};
    std::string registered;
    int32_t register_result{7};
    int loads{};
    void* load_receiver{};
    std::string loaded;
    int32_t load_result{42};
};

int32_t on_open(void* context, uint32_t rate, uint16_t bits, uint16_t channels, uint32_t window) {
    auto* stage = static_cast<Stage*>(context);
    stage->order.emplace_back("open");
    ++stage->opens;
    stage->rate = rate;
    stage->bits = bits;
    stage->channels = channels;
    stage->window = window;
    return stage->open_result;
}

void on_music(void* context) {
    auto* stage = static_cast<Stage*>(context);
    ++stage->music;
    stage->order.emplace_back("music");
}

const char* on_lookup(void* context, const char* key) {
    auto* stage = static_cast<Stage*>(context);
    if (stage->lookups.empty())
        stage->failed_at_first_lookup = stage->state->sound_failed;
    stage->lookups.emplace_back(key);
    stage->order.emplace_back("lookup");
    // The next lookup overwrites the text returned by the previous one.
    if (std::string_view(key) == "GENERIC_ERROR_TITLE")
        std::memcpy(stage->lookup_buffer, "Error", sizeof("Error"));
    else
        std::memcpy(stage->lookup_buffer, "Cannot start sound. ", sizeof("Cannot start sound. "));
    return stage->lookup_buffer;
}

const char* on_error(void* context) {
    auto* stage = static_cast<Stage*>(context);
    stage->order.emplace_back("error");
    return stage->error;
}

void on_notice(void* context, const char* title, const char* text) {
    auto* stage = static_cast<Stage*>(context);
    ++stage->notices;
    stage->notice_title = title;
    stage->notice_body = text;
    stage->order.emplace_back("notice");
}

int32_t on_find(void* context, const char* name) {
    auto* stage = static_cast<Stage*>(context);
    stage->order.emplace_back("find");
    stage->searched = name;
    return stage->find_result;
}

int32_t on_play(
    void* context, uint32_t sample, int32_t volume, int32_t priority, int32_t pan, uint8_t flag
) {
    auto* stage = static_cast<Stage*>(context);
    stage->order.emplace_back("play");
    ++stage->plays;
    stage->sample = sample;
    stage->volume = volume;
    stage->priority = priority;
    stage->pan = pan;
    stage->flag = flag;
    if (sample == 0)
        return 0;
    return stage->play_result;
}

int32_t on_register(void* context, const char* name) {
    auto* stage = static_cast<Stage*>(context);
    stage->order.emplace_back("register");
    ++stage->registers;
    stage->registered = name;
    return stage->register_result;
}

struct Handler {
    Stage* stage{};
};

int32_t on_load(void* handler, const char* name) {
    auto* box = static_cast<Handler*>(handler);
    ++box->stage->loads;
    box->stage->load_receiver = handler;
    box->stage->loaded = name;
    return box->stage->load_result;
}

PlaybackHooks hooks_for(Stage& stage) {
    PlaybackHooks hooks{};
    hooks.context = &stage;
    hooks.open_device = on_open;
    hooks.start_music = on_music;
    hooks.lookup_text = on_lookup;
    hooks.device_error = on_error;
    hooks.show_notice = on_notice;
    hooks.find_sound = on_find;
    hooks.play_sample = on_play;
    hooks.register_sound = on_register;
    hooks.load_wave = on_load;
    return hooks;
}

struct Scene {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    oa::kingdoms::KingdomsMatchSettings settings{};
    SoundGate gate{1, 1};
    PlaybackState state{};
    SoundPlace place{100 << 16, 0, 200 << 16};
    ViewCells view{40, 30};
    std::vector<MapPlot> plots;
    std::vector<uint16_t> sight;
    std::vector<uint8_t> los;
    Stage stage{};
    PlaybackHooks hooks{hooks_for(stage)};

    Scene() : plots(7 * 13), sight(32 * 32), los(32 * 32) {
        stage.state = &state;
        game->map_tiles_x = 7;
        game->map_tiles_y = 13;
        game->view_x = 100;
        game->view_y = 200;
        game->window = 0xabc;
        game->players[0].los_pitch = 32;
        game->players[0].los_rows = 32;
        game->sound_handle[2] = 0x55;
        sight[6 * 32 + 3] = 1;
        los[6 * 32 + 3] = 1;
    }

    int32_t play(int32_t index, int32_t priority = 4) {
        return audio_play_positional(
            *game,
            settings,
            gate,
            state,
            place,
            index,
            priority,
            view,
            plots,
            sight.data(),
            los.data(),
            hooks
        );
    }

    int32_t named(const char* name, int32_t priority = 4) {
        return play_named_at(
            *game,
            settings,
            gate,
            state,
            place,
            name,
            priority,
            view,
            plots,
            sight.data(),
            los.data(),
            hooks
        );
    }
};

#ifndef _WIN32
template <typename Call>
void expect_abort(const char* text, Call&& call) {
    int ends[2] = {-1, -1};
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child < 0) {
        close(ends[0]);
        close(ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        // Observe the abort without asking the host to save a crash dump.
        std::signal(SIGABRT, [](int signal) { _exit(signal); });
        if (dup2(ends[1], STDERR_FILENO) != -1)
            call();
        _exit(0);
    }
    close(ends[1]);
    char buffer[512] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(ends[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(ends[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
    OA_CHECK(std::strstr(buffer, text) != nullptr);
}
#endif

void check_published() {
    using namespace oa::kingdoms::audio::sound;
    OA_CHECK(device_sample_rate == 22050);
    OA_CHECK(device_bits == 16);
    OA_CHECK(device_channels == 2);
    OA_CHECK(startup_wave == "sounds\\menubutton.wav");
    OA_CHECK(startup_pause_ms == 200);
    OA_CHECK(startup_volume == 0);
    OA_CHECK(startup_priority == 0);
    OA_CHECK(startup_pan == 0);
    OA_CHECK(startup_flag == 0);
    OA_CHECK(volume_in_view == 127);
    OA_CHECK(volume_outside_view == 64);
    OA_CHECK(pan_min == 0);
    OA_CHECK(pan_max == 127);
    OA_CHECK(missing_sound_index == 0xffff);
    OA_CHECK(cell_shift == 20);
    OA_CHECK(cell_bias == 0xfffff);
    OA_CHECK(play_once == 0);
}

// Reference cases, generated: set sjsvjjtpyk, 2 cases. Do not edit by hand.
enum DeviceBuffer : int8_t { device_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeviceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DeviceCase {
    uint32_t game_window{};
    uint32_t game_device{};
    DeviceRef match{};
    uint8_t failed{};
    bool failed_written{};
    uint8_t failed_after{};
    /// Index into device_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DeviceCase device_cases[] = {
    {2748u, 305419896u, {device_game, 0}, 1u, false, 0, 0, 2},
    {2748u, 305419896u, {device_game, 0}, 0u, false, 0, 2, 2},
};

enum DeviceCalled : uint8_t { device_calls_open, device_calls_music };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DeviceCall {
    DeviceCalled called{};
    uint8_t argument_count{};
    DeviceRef arguments[5]{};
    DeviceRef result{};
};

inline constexpr DeviceCall device_calls[] = {
    {device_calls_open, 5, {{-1, 305419896}, {-1, 22050}, {-1, 16}, {-1, 2}, {-1, 2748}}, {-1, 2}},
    {device_calls_music, 1, {{-1, 305419896}}, {-1, 0}},
    {device_calls_open,
     5,
     {{-1, 305419896}, {-1, 22050}, {-1, 16}, {-1, 2}, {-1, 2748}},
     {-1, 2147483648}},
    {device_calls_music, 1, {{-1, 305419896}}, {-1, 0}},
};
// End of reference cases sjsvjjtpyk.

void check_device() {
    for (const auto& test : device_cases) {
        Scene scene;
        const auto& open = device_calls[test.first_call];
        scene.game->window = test.game_window;
        scene.game->mission_object = test.game_device;
        scene.state.sound_failed = test.failed;
        scene.stage.open_result = static_cast<int32_t>(open.result.offset);
        audio_report_init_failure(*scene.game, scene.state, scene.hooks);
        OA_CHECK(scene.stage.order.size() == test.call_count);
        OA_CHECK(scene.stage.order == std::vector<std::string>({"open", "music"}));
        OA_CHECK(scene.stage.rate == open.arguments[1].offset);
        OA_CHECK(scene.stage.bits == open.arguments[2].offset);
        OA_CHECK(scene.stage.channels == open.arguments[3].offset);
        OA_CHECK(scene.stage.window == open.arguments[4].offset);
        OA_CHECK(scene.stage.music == 1);
        OA_CHECK(scene.stage.lookups.empty());
        OA_CHECK(scene.stage.notices == 0);
        OA_CHECK(
            scene.state.sound_failed == (test.failed_written ? test.failed_after : test.failed)
        );
    }

    Scene failed;
    failed.stage.open_result = 0;
    audio_report_init_failure(*failed.game, failed.state, failed.hooks);
    OA_CHECK(failed.stage.failed_at_first_lookup == 1);
    OA_CHECK(failed.state.sound_failed == 1);
    OA_CHECK(failed.stage.music == 0);
    OA_CHECK(
        failed.stage.lookups ==
        std::vector<std::string>({"SOUND_INIT_ERROR_MESSAGE", "GENERIC_ERROR_TITLE"})
    );
    OA_CHECK(
        failed.stage.order ==
        std::vector<std::string>({"open", "lookup", "error", "lookup", "notice"})
    );
    OA_CHECK(failed.stage.notice_title == "Error");
    OA_CHECK(failed.stage.notice_body == "Cannot start sound. driver");
}

// Reference cases, generated: set rqyrmqrwkv, 21 cases. Do not edit by hand.
enum PlacedBuffer : int8_t {
    placed_point,
    placed_game,
    placed_root,
    placed_settings,
    placed_gate,
    placed_grid
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlacedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlacedCase {
    int32_t index{};
    int32_t priority{};
    PlacedRef place{};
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
    PlacedRef game_sight{};
    PlacedRef root_settings{};
    PlacedRef root_gate{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    PlacedRef match{};
    PlacedRef owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into placed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlacedCase placed_cases[] = {
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     0,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     44564480,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     2,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     44630016,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     4,
     2},
    {2,
     4,
     {placed_point, 0},
     48496640,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     6,
     2},
    {2,
     4,
     {placed_point, 0},
     48562176,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     8,
     2},
    {2,
     4,
     {placed_point, 0},
     8650752,
     0,
     3276800,
     32u,
     64u,
     85u,
     100,
     50,
     305419896u,
     5,
     8,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     10,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13041664,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     12,
     2},
    {2,
     4,
     {placed_point, 0},
     6291456,
     0,
     0,
     32u,
     64u,
     85u,
     0,
     0,
     305419896u,
     4,
     4,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     14,
     2},
    {2,
     4,
     {placed_point, 0},
     0,
     0,
     0,
     32u,
     64u,
     85u,
     33,
     0,
     305419896u,
     4,
     4,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     16,
     2},
    {2,
     4,
     {placed_point, 0},
     0,
     0,
     0,
     32u,
     64u,
     85u,
     1,
     0,
     305419896u,
     5,
     1,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     18,
     2},
    {2,
     4,
     {placed_point, 0},
     5177344,
     0,
     0,
     32u,
     64u,
     85u,
     0,
     0,
     305419896u,
     5,
     1,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     20,
     2},
    {2,
     4,
     {placed_point, 0},
     655360,
     0,
     0,
     32u,
     64u,
     85u,
     0,
     0,
     305419896u,
     -3,
     1,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     22,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     0,
     24,
     1},
    {2,
     4,
     {placed_point, 0},
     -1,
     0,
     0,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     0,
     25,
     1},
    {2,
     4,
     {placed_point, 0},
     -1048576,
     0,
     0,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     0,
     26,
     1},
    {2,
     4,
     {placed_point, 0},
     -1048577,
     0,
     0,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     0,
     27,
     1},
    {2,
     4,
     {placed_point, 0},
     -2147483647,
     0,
     0,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     0,
     28,
     1},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     268435457,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     29,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     134217728,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     31,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13107200,
     32u,
     64u,
     85u,
     2147483647,
     200,
     305419896u,
     40,
     30,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     33,
     2},
    {2,
     4,
     {placed_point, 0},
     6553600,
     0,
     13107200,
     32u,
     64u,
     85u,
     100,
     200,
     305419896u,
     40,
     268435457,
     {placed_grid, 0},
     {placed_settings, 0},
     {placed_gate, 0},
     1,
     1u,
     {placed_game, 0},
     {placed_root, 0},
     0u,
     9,
     35,
     2},
};

enum PlacedCalled : uint8_t { placed_calls_cell, placed_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlacedCall {
    PlacedCalled called{};
    uint8_t argument_count{};
    PlacedRef arguments[6]{};
    PlacedRef result{};
};

inline constexpr PlacedCall placed_calls[] = {
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 32}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 42}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 32}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 42}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 32}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 46}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 96}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 46}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 96}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 8}, {-1, 3}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 32}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 0}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 127}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 0}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 38}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 4}, {-1, 0}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 101}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 30}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 0}},
    {placed_calls_cell, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {placed_calls_cell, 2, {{-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {placed_calls_cell, 2, {{-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {placed_calls_cell, 2, {{-1, 4294965249}, {-1, 0}}, {-1, 0}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 64}, {-1, 4}, {-1, 43}, {-1, 0}},
     {-1, 9}},
    {placed_calls_cell, 2, {{-1, 6}, {-1, 12}}, {-1, 1}},
    {placed_calls_play,
     6,
     {{-1, 305419896}, {-1, 85}, {-1, 127}, {-1, 4}, {-1, 32}, {-1, 0}},
     {-1, 9}},
};
// End of reference cases rqyrmqrwkv.

void check_placed() {
    for (const auto& test : placed_cases) {
        Scene scene;
        scene.place = {test.point_x, test.point_y, test.point_z};
        scene.view = {test.game_width, test.game_height};
        scene.game->view_x = test.game_left;
        scene.game->view_y = test.game_top;
        scene.game->mission_object = test.game_device;
        scene.game->players[0].los_pitch = test.game_pitch;
        scene.game->players[0].los_rows = test.game_rows;
        scene.game->sound_handle[test.index] = test.game_sample;
        scene.sight.assign(test.game_pitch * test.game_rows, 0xffff);
        scene.gate = {test.gate_armed, test.gate_mark};
        scene.state.sound_failed = test.failed;

        const auto& cell = placed_calls[test.first_call];
        const auto x = static_cast<int32_t>(cell.arguments[0].offset);
        const auto z = static_cast<int32_t>(cell.arguments[1].offset);
        OA_CHECK(whole_cell(scene.place.x) == x);
        OA_CHECK(whole_cell(scene.place.z) == z);
        // Put an accepted cell at the last plot. A rejected one is off the map.
        if (cell.result.offset != 0) {
            scene.game->map_tiles_x = x + 1;
            scene.game->map_tiles_y = z + 1;
            scene.plots.resize(static_cast<size_t>((x + 1) * (z + 1)));
        } else {
            scene.game->map_tiles_x = 0;
        }
        OA_CHECK(scene.play(test.index, test.priority) == test.result);
        OA_CHECK(scene.stage.plays == static_cast<int>(test.call_count) - 1);
        if (test.call_count == 2) {
            const auto& play = placed_calls[test.first_call + 1];
            OA_CHECK(scene.stage.sample == play.arguments[1].offset);
            OA_CHECK(scene.stage.volume == play.arguments[2].offset);
            OA_CHECK(scene.stage.priority == play.arguments[3].offset);
            OA_CHECK(scene.stage.pan == play.arguments[4].offset);
            OA_CHECK(scene.stage.flag == play.arguments[5].offset);
        }
    }
}

void expect_base_play(Scene& scene, int32_t index = 2) {
    const int before = scene.stage.plays;
    OA_CHECK(scene.play(index) == 9);
    OA_CHECK(scene.stage.plays == before + 1);
    OA_CHECK(scene.stage.sample == 0x55);
    OA_CHECK(scene.stage.volume == 127);
    OA_CHECK(scene.stage.pan == 32);
}

void check_gates() {
    Scene closed;
    // A lookup of the in-bounds cell would require a plot here.
    closed.plots.clear();
    closed.gate.armed = 0;
    OA_CHECK(closed.play(2) == 0);
    closed.gate = {1, 0};
    OA_CHECK(closed.play(2) == 0);
    closed.gate.mark = 1;
    closed.state.sound_failed = 1;
    OA_CHECK(closed.play(2) == 0);
    closed.state.sound_failed = 2;
    OA_CHECK(closed.play(2) == 0);
    closed.state.sound_failed = 0;
    OA_CHECK(closed.play(0xffff) == 0);
    OA_CHECK(closed.stage.plays == 0);

    Scene open;
    open.gate.armed = 0x100;
    expect_base_play(open);
    open.gate.armed = INT32_MIN;
    expect_base_play(open);
    open.gate = {1, 0x80};
    expect_base_play(open);
    open.gate.mark = 1;
    open.game->sound_handle[1023] = 0x55;
    expect_base_play(open, 1023);

    Scene last;
    last.game->periodic_seat = 10;
    last.game->players[10].los_pitch = 32;
    last.game->players[10].los_rows = 32;
    last.sight.assign(1024, 0xffff);
    expect_base_play(last);

    Scene quiet;
    quiet.game->sound_handle[2] = 0;
    OA_CHECK(quiet.play(2) == 0);
    OA_CHECK(quiet.stage.plays == 1);
    OA_CHECK(quiet.stage.sample == 0);
}

void check_sight() {
    Scene scene;
    scene.game->map_tiles_x = 6;
    OA_CHECK(scene.play(2) == 0);
    scene.game->map_tiles_x = 7;
    scene.game->map_tiles_y = 12;
    OA_CHECK(scene.play(2) == 0);
    scene.game->map_tiles_y = 13;
    OA_CHECK(scene.stage.plays == 0);
    expect_base_play(scene);

    Scene seat;
    seat.game->periodic_seat = 3;
    seat.game->players[0].los_pitch = 0;
    seat.game->players[0].los_rows = 0;
    seat.game->players[3].los_pitch = 32;
    seat.game->players[3].los_rows = 32;
    seat.sight[6 * 32 + 3] = 8;
    expect_base_play(seat);
    seat.sight[6 * 32 + 3] = 1;
    OA_CHECK(seat.play(2) == 0);
    seat.sight[6 * 32 + 3] = 0;
    seat.settings.los_on = 1;
    seat.los[6 * 32 + 3] = 0;
    OA_CHECK(seat.play(2) == 0);
    OA_CHECK(seat.stage.plays == 1);
    seat.los[6 * 32 + 3] = 2;
    expect_base_play(seat);

    Scene hidden;
    hidden.view.width = 0;
    hidden.sight[6 * 32 + 3] = 0;
    OA_CHECK(hidden.play(2) == 0);
    OA_CHECK(hidden.stage.plays == 0);

    Scene raised;
    raised.place = {32 << 16, 64 << 16, 32 << 16};
    raised.game->view_x = 32;
    raised.game->view_y = 32;
    raised.game->players[0].los_pitch = 4;
    raised.game->players[0].los_rows = 4;
    raised.sight.assign(16, 0);
    raised.sight[1] = 1;
    expect_base_play(raised);
}

// Reference cases, generated: set yxggprtzsr, 3 cases. Do not edit by hand.
enum NamedBuffer : int8_t { named_text, named_point };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NamedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NamedCase {
    NamedRef key{};
    int32_t priority{};
    NamedRef place{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int32_t result{};
    /// Index into named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NamedCase named_cases[] = {
    {{named_text, 0}, 4, {named_point, 0}, 6553600, 0, 13107200, 9, 0, 2},
    {{named_text, 0}, 4, {named_point, 0}, 6553600, 0, 13107200, 9, 2, 3},
    {{named_text, 0}, 4, {named_point, 0}, 6553600, 0, 13107200, 9, 5, 3},
};

enum NamedCalled : uint8_t { named_calls_find, named_calls_add, named_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NamedCall {
    NamedCalled called{};
    uint8_t argument_count{};
    NamedRef arguments[3]{};
    NamedRef result{};
};

inline constexpr NamedCall named_calls[] = {
    {named_calls_find, 1, {{named_text, 0}}, {-1, 2}},
    {named_calls_play, 3, {{-1, 2}, {-1, 4}, {named_point, 0}}, {-1, 9}},
    {named_calls_find, 1, {{named_text, 0}}, {-1, 65535}},
    {named_calls_add, 2, {{-1, 0}, {named_text, 0}}, {-1, 7}},
    {named_calls_play, 3, {{-1, 7}, {-1, 4}, {named_point, 0}}, {-1, 9}},
    {named_calls_find, 1, {{named_text, 0}}, {-1, 65535}},
    {named_calls_add, 2, {{-1, 0}, {named_text, 0}}, {-1, 0}},
    {named_calls_play, 3, {{-1, 0}, {-1, 4}, {named_point, 0}}, {-1, 9}},
};
// End of reference cases yxggprtzsr.

void check_named() {
    for (const auto& test : named_cases) {
        Scene scene;
        scene.place = {test.point_x, test.point_y, test.point_z};
        const auto& find = named_calls[test.first_call];
        const auto& play = named_calls[test.first_call + test.call_count - 1];
        const bool registers = test.call_count == 3;
        scene.stage.find_result = static_cast<int32_t>(find.result.offset);
        if (registers)
            scene.stage.register_result =
                static_cast<int32_t>(named_calls[test.first_call + 1].result.offset);
        scene.game->sound_handle[2] = 0;
        scene.game->sound_handle[play.arguments[0].offset] = 0x55;
        OA_CHECK(scene.named("horn", test.priority) == test.result);
        OA_CHECK(scene.stage.searched == "horn");
        OA_CHECK(scene.stage.registers == (registers ? 1 : 0));
        if (registers) {
            OA_CHECK(scene.stage.registered == "horn");
            OA_CHECK(scene.stage.order == std::vector<std::string>({"find", "register", "play"}));
        } else {
            OA_CHECK(scene.stage.order == std::vector<std::string>({"find", "play"}));
        }
        OA_CHECK(scene.stage.sample == 0x55);
        OA_CHECK(scene.stage.priority == play.arguments[1].offset);
        OA_CHECK(scene.stage.volume == 127);
        OA_CHECK(scene.stage.pan == 32);
    }
}

// Reference cases, generated: set hztrsghgjq, 2 cases. Do not edit by hand.
enum WaveBuffer : int8_t { wave_text, wave_object, wave_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaveCase {
    WaveRef file{};
    WaveRef object_methods{};
    WaveRef handler{};
    int32_t result{};
    /// Index into wave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WaveCase wave_cases[] = {
    {{wave_text, 0}, {wave_methods, 0}, {-1, 0}, -1, 0, 0},
    {{wave_text, 0}, {wave_methods, 0}, {wave_object, 0}, 42, 0, 1},
};

enum WaveCalled : uint8_t { wave_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WaveCall {
    WaveCalled called{};
    uint8_t argument_count{};
    WaveRef arguments[2]{};
    WaveRef result{};
};

inline constexpr WaveCall wave_calls[] = {
    {wave_calls_load, 2, {{wave_object, 0}, {wave_text, 0}}, {-1, 42}},
};
// End of reference cases hztrsghgjq.

void check_handler() {
    for (const auto& test : wave_cases) {
        Scene scene;
        Handler box{&scene.stage};
        auto* handler = test.handler.buffer == wave_object ? &box : nullptr;
        if (handler != nullptr)
            scene.stage.load_result =
                static_cast<int32_t>(wave_calls[test.first_call].result.offset);
        OA_CHECK(load_handler_wave(handler, "a.wav", scene.hooks) == test.result);
        OA_CHECK(scene.stage.loads == static_cast<int>(test.call_count));
        if (test.call_count != 0) {
            OA_CHECK(scene.stage.load_receiver == &box);
            OA_CHECK(scene.stage.loaded == "a.wav");
        }
    }
}

void check_aborts() {
#ifndef _WIN32
    Scene scene;
    scene.hooks.find_sound = nullptr;
    expect_abort("not implemented: find_sound", [&] { (void)scene.named("horn"); });
    expect_abort("audio_play_positional: sound table", [&] { (void)scene.play(1024); });
    expect_abort("audio_play_positional: sound table", [&] { (void)scene.play(-1); });
    scene.game->periodic_seat = 11;
    expect_abort("not implemented: periodic seat", [&] { (void)scene.play(2); });
    scene.game->periodic_seat = 0;
    scene.view.width = 0;
    expect_abort("audio_play_positional: view width", [&] { (void)scene.play(2); });
    scene.view.width = 0x10000000;
    expect_abort("audio_play_positional: view width", [&] { (void)scene.play(2); });
#endif
}

struct WaveOut {
    int32_t count{2};
    bool get_ok[2]{false, true};
    uint32_t packed[2]{0, 0x55aa7788u};
    uint32_t written[2]{};
    int sets{0};
    bool set_ok[2]{true, true};
};

int32_t wave_count(void* context) {
    return static_cast<WaveOut*>(context)->count;
}

bool wave_get(void* context, int32_t device, uint32_t* packed) {
    auto* wave = static_cast<WaveOut*>(context);
    if (device < 0 || device >= 2 || !wave->get_ok[device])
        return false;
    *packed = wave->packed[device];
    return true;
}

bool wave_set(void* context, int32_t device, uint32_t packed) {
    auto* wave = static_cast<WaveOut*>(context);
    ++wave->sets;
    if (device < 0 || device >= 2 || !wave->set_ok[device])
        return false;
    wave->written[device] = packed;
    return true;
}

struct OpenProbe {
    int opens{0};
};

oa::audio::DeviceResult open_ok(void* context) {
    ++static_cast<OpenProbe*>(context)->opens;
    return oa::audio::DeviceResult::ok;
}

oa::audio::DeviceResult format_ok(void*, oa::audio::PcmFormat) {
    return oa::audio::DeviceResult::ok;
}

void check_shared() {
    oa::audio::game_audio::Registry registry;
    registry.add("", "empty.wav");
    registry.add("Unload", "unload.wav");
    OA_CHECK(registry.find("unload") == 1);
    OA_CHECK(registry.find("UNLOAD") == 1);
    OA_CHECK(registry.find("") == 0xffff);
    OA_CHECK(registry.find("nope") == 0xffff);
    OA_CHECK(oa::audio::game_audio::missing_sound == 0xffff);

    // A registry stores each key separately. With consecutive match rows,
    // a B after the 32 As prevents a match with just the As. Two following
    // lowercase zs make the longer, mixed-case name match instead.
    const std::string full(32, 'A');
    oa::audio::game_audio::Registry separate;
    separate.add(full, "a.wav");
    separate.add("B", "b.wav");
    OA_CHECK(separate.find(full) == 0);
    OA_CHECK(separate.find(full + "Z") == 0xffff);
    oa::audio::game_audio::Registry suffix;
    suffix.add(full, "a.wav");
    suffix.add("zz", "z.wav");
    OA_CHECK(suffix.find(std::string(32, 'a') + "ZZ") == 0xffff);

    auto mixer = std::make_unique<oa::audio::Mixer>();
    mixer_set_voice_limit(*mixer, 8);
    OA_CHECK(mixer_voice_limit(*mixer) == 8);
    mixer->voice_count = 3;
    // Three voices in use leave the stored limit at 8. The game would report
    // the free voices, which is 5.
    OA_CHECK(mixer_voice_limit(*mixer) == 8);

    oa::audio::Voice voices[3]{};
    voices[0].buffer = 1;
    voices[0].priority = 5;
    voices[0].stamp = 10;
    voices[1].buffer = 1;
    voices[1].priority = 2;
    voices[1].stamp = 30;
    voices[2].buffer = 1;
    voices[2].repeating = 1;
    voices[2].priority = 1;
    voices[2].stamp = 1;
    OA_CHECK(
        voice_to_stop(
            voices,
            3,
            &oa::audio::Voice::buffer,
            &oa::audio::Voice::stamp,
            &oa::audio::Voice::repeating,
            &oa::audio::Voice::priority,
            true,
            4
        ) == 1
    );
    voices[0].priority = 2;
    voices[0].stamp = 30;
    voices[1].priority = 2;
    voices[1].stamp = 10;
    OA_CHECK(
        voice_to_stop(
            voices,
            3,
            &oa::audio::Voice::buffer,
            &oa::audio::Voice::stamp,
            &oa::audio::Voice::repeating,
            &oa::audio::Voice::priority,
            true,
            4
        ) == 1
    );
    voices[0].priority = 4;
    voices[1].priority = 9;
    OA_CHECK(
        voice_to_stop(
            voices,
            2,
            &oa::audio::Voice::buffer,
            &oa::audio::Voice::stamp,
            &oa::audio::Voice::repeating,
            &oa::audio::Voice::priority,
            true,
            4
        ) == 2
    );
    // A repeating value of 2 has its low bit clear, so this voice gives way.
    // The game leaves a voice with any nonzero flag playing.
    voices[0].buffer = 1;
    voices[0].repeating = 2;
    voices[0].priority = 1;
    voices[0].stamp = 5;
    OA_CHECK(
        voice_to_stop(
            voices,
            1,
            &oa::audio::Voice::buffer,
            &oa::audio::Voice::stamp,
            &oa::audio::Voice::repeating,
            &oa::audio::Voice::priority,
            true,
            4
        ) == 0
    );

    WaveOut wave;
    mixer->sink.context = &wave;
    mixer->sink.wave_out_count = wave_count;
    mixer->sink.get_wave_out_volume = wave_get;
    mixer->sink.set_wave_out_volume = wave_set;
    mixer->wave_out_count = 2;
    OA_CHECK(mixer_wave_out_volume(*mixer) == 0x7788);
    wave.get_ok[1] = false;
    OA_CHECK(mixer_wave_out_volume(*mixer) == 0xffffffffu);
    wave.get_ok[0] = true;
    wave.get_ok[1] = true;
    OA_CHECK(!mixer_set_wave_out_volume(*mixer, 0x1234));
    OA_CHECK(wave.written[0] == 0x12341234u);
    OA_CHECK(wave.written[1] == 0x12341234u);
    // A negative level is written as 0. The game leaves the device unchanged
    // when the saved level is negative.
    OA_CHECK(!mixer_set_wave_out_volume(*mixer, -5));
    OA_CHECK(wave.written[0] == 0);
    OA_CHECK(!mixer_set_wave_out_volume(*mixer, 0x10000));
    OA_CHECK(wave.written[0] == 0xffffffffu);
    wave.set_ok[1] = false;
    OA_CHECK(mixer_set_wave_out_volume(*mixer, 1));
    const int sets = wave.sets;
    mixer->wave_out_count = 0;
    OA_CHECK(!mixer_set_wave_out_volume(*mixer, 3));
    OA_CHECK(wave.sets == sets);

    OpenProbe probe;
    mixer->device_open = 0;
    mixer->sink.context = &probe;
    mixer->sink.open_device = open_ok;
    mixer->sink.set_primary_format = format_ok;
    OA_CHECK(mixer_open_device(*mixer, oa::audio::PcmFormat{22050, 16, 2}));
    OA_CHECK(mixer->primary.sample_rate == 22050);
    OA_CHECK(mixer->primary.bits == 16);
    OA_CHECK(mixer->primary.channels == 2);
    OA_CHECK(probe.opens == 1);
    // A second open still returns true. The game returns 0 when the device is
    // already open, and then it does not start music.
    OA_CHECK(mixer_open_device(*mixer, oa::audio::PcmFormat{22050, 16, 2}));
    OA_CHECK(probe.opens == 1);
}

// clang-format off
// Reference cases, generated: set xyqjvpyqhq, 6 cases. Do not edit by hand.
enum SoundKeyBuffer : int8_t { sound_key_game, sound_key_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SoundKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SoundKeyCase {
    const char* name{};
    SoundKeyRef key{};
    int32_t game_count{};
    uint8_t game_first{};
    uint8_t game_second{};
    uint8_t game_third{};
    uint8_t text_letter{};
    SoundKeyRef active{};
    int32_t result{};
    /// Index into sound_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SoundKeyCase sound_key_cases[] = {
    {"empty", {sound_key_text, 0}, 0, 65u, 66u, 67u, 65u, {sound_key_game, 0}, 65535, 0, 0},
    {"lower", {sound_key_text, 0}, 3, 65u, 66u, 67u, 97u, {sound_key_game, 0}, 0, 0, 1},
    {"gap", {sound_key_text, 0}, 3, 65u, 0u, 66u, 98u, {sound_key_game, 0}, 2, 1, 2},
    {"blank", {sound_key_text, 0}, 3, 65u, 66u, 0u, 0u, {sound_key_game, 0}, 65535, 3, 2},
    {"missing", {sound_key_text, 0}, 2, 65u, 66u, 67u, 67u, {sound_key_game, 0}, 65535, 5, 2},
    {"first", {sound_key_text, 0}, 3, 97u, 65u, 65u, 65u, {sound_key_game, 0}, 0, 7, 1},
};
enum SoundKeyCalled : uint8_t { sound_key_calls_compare };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SoundKeyCall {
    SoundKeyCalled called{};
    uint8_t argument_count{};
    SoundKeyRef arguments[2]{};
    SoundKeyRef result{};
};
inline constexpr SoundKeyCall sound_key_calls[] = {
    {sound_key_calls_compare, 2, {{sound_key_game, 20092}, {sound_key_text, 0}}, {-1, 0}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20092}, {sound_key_text, 0}}, {-1, 1}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20156}, {sound_key_text, 0}}, {-1, 0}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20092}, {sound_key_text, 0}}, {-1, 1}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20124}, {sound_key_text, 0}}, {-1, 1}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20092}, {sound_key_text, 0}}, {-1, 1}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20124}, {sound_key_text, 0}}, {-1, 1}},
    {sound_key_calls_compare, 2, {{sound_key_game, 20092}, {sound_key_text, 0}}, {-1, 0}},
};
// End of reference cases xyqjvpyqhq.
// clang-format on

void check_sound_key(const SoundKeyCase& row) {
    char keys[3][OA_KINGDOMS_SOUND_NAME_BYTES]{};
    keys[0][0] = static_cast<char>(row.game_first);
    keys[1][0] = static_cast<char>(row.game_second);
    keys[2][0] = static_cast<char>(row.game_third);
    const char name[]{static_cast<char>(row.text_letter), 0};
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const auto& call = sound_key_calls[row.first_call + i];
        const auto offset =
            call.arguments[0].offset - offsetof(oa::kingdoms::KingdomsGame, sound_key);
        const auto index = offset / sizeof(keys[0]);
        OA_CHECK(call.arguments[0].buffer == sound_key_game);
        OA_CHECK(call.arguments[1].buffer == sound_key_text);
        OA_CHECK(index < std::size(keys));
        if (index < std::size(keys)) {
            const auto found = oa::audio::game_audio::find_sound_key({keys + index, 1}, name);
            OA_CHECK((found == 0) == (call.result.offset == 0));
        }
    }
    OA_CHECK(
        oa::audio::game_audio::find_sound_key({keys, static_cast<size_t>(row.game_count)}, name) ==
        row.result
    );
}
} // namespace

int main() {
    for (const auto& row : sound_key_cases)
        check_sound_key(row);
    check_published();
    check_device();
    check_placed();
    check_gates();
    check_sight();
    check_named();
    check_handler();
    check_aborts();
    check_shared();
    return oa::test::check_exit_status();
}
