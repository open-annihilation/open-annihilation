// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opens the device, plays a sound at a map position, and loads a wave
// through the handler. Expected levels are literals.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/audio/game_audio.hpp"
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
using oa::kingdoms::audio::sound::PlacedLevel;
using oa::kingdoms::audio::sound::SoundGate;
using oa::kingdoms::audio::sound::SoundPlace;
using oa::kingdoms::audio::sound::ViewCells;
using oa::kingdoms::audio::sound::audio_play_positional;
using oa::kingdoms::audio::sound::audio_report_init_failure;
using oa::kingdoms::audio::sound::load_handler_wave;
using oa::kingdoms::audio::sound::play_named_at;
using oa::kingdoms::audio::sound::placed_level;

struct Stage {
    int opens{};
    uint32_t rate{};
    uint16_t bits{};
    uint16_t channels{};
    uint32_t window{};
    int32_t open_result{1};
    int music{};
    std::vector<std::string> lookups;
    const char* message{"Cannot start sound. "};
    const char* title{"Error"};
    const char* error{"driver"};
    int notices{};
    std::string notice_title;
    std::string notice_body;
    std::vector<std::string> order;
    int cells{};
    int32_t cell_x{};
    int32_t cell_z{};
    int32_t cell_result{1};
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
    stage->lookups.emplace_back(key);
    stage->order.emplace_back("lookup");
    if (std::string_view(key) == "GENERIC_ERROR_TITLE")
        return stage->title;
    return stage->message;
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

int32_t on_cell(void* context, int32_t cell_x, int32_t cell_z) {
    auto* stage = static_cast<Stage*>(context);
    ++stage->cells;
    stage->cell_x = cell_x;
    stage->cell_z = cell_z;
    return stage->cell_result;
}

int32_t on_play(
    void* context, uint32_t sample, int32_t volume, int32_t priority, int32_t pan, uint8_t flag
) {
    auto* stage = static_cast<Stage*>(context);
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
    hooks.cell_on_map = on_cell;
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
    SoundPlace place{};
    ViewCells view{40, 30};
    std::vector<uint16_t> sight{};
    std::vector<uint8_t> los{};
    Stage stage{};
    PlaybackHooks hooks{};

    void arm() {
        game->view_x = 100;
        game->view_y = 200;
        game->window = 0xabc;
        game->periodic_seat = 0;
        game->players[0].los_pitch = 8;
        game->players[0].los_rows = 8;
        game->sound_count = 8;
        game->sound_handle[2] = 0x55;
        sight.assign(64, 0);
        sight[51] = 1;
        los.assign(64, 0);
        los[51] = 1;
        place.x = 100 << 16;
        place.y = 0;
        place.z = 200 << 16;
        hooks = hooks_for(stage);
    }

    int32_t play(int32_t index) {
        return audio_play_positional(
            *game, settings, gate, state, place, index, 4, view, sight.data(), los.data(), hooks
        );
    }

    int32_t named(const char* name) {
        return play_named_at(
            *game, settings, gate, state, place, name, 4, view, sight.data(), los.data(), hooks
        );
    }
};

void put_key(oa::kingdoms::KingdomsGame& game, int index, const char* text) {
    std::memset(game.sound_key[index], 0, OA_KINGDOMS_SOUND_NAME_BYTES);
    if (text == nullptr)
        return;
    for (int i = 0; text[i] != '\0' && i < OA_KINGDOMS_SOUND_NAME_BYTES; ++i)
        game.sound_key[index][i] = text[i];
}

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
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(buffer, text) != nullptr);
}
#endif

void check_published() {
    using namespace oa::kingdoms::audio::sound;
    OA_CHECK(not_implemented_playback().empty());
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

    const PlacedLevel left = placed_level(100, 200, 100, 200, 40, 30);
    OA_CHECK(left.volume == 127);
    OA_CHECK(left.pan == 32);
    const PlacedLevel center = placed_level(132, 50, 100, 50, 5, 8);
    OA_CHECK(center.volume == 127);
    OA_CHECK(center.pan == 64);
    const PlacedLevel right = placed_level(740, 200, 100, 200, 40, 30);
    OA_CHECK(right.volume == 127);
    OA_CHECK(right.pan == 96);
    const PlacedLevel past_right = placed_level(741, 200, 100, 200, 40, 30);
    OA_CHECK(past_right.volume == 64);
    OA_CHECK(past_right.pan == 96);
    const PlacedLevel above = placed_level(100, 199, 100, 200, 40, 30);
    OA_CHECK(above.volume == 64);
    OA_CHECK(above.pan == 32);
    const PlacedLevel high = placed_level(96, 0, 0, 0, 4, 4);
    OA_CHECK(high.volume == 64);
    OA_CHECK(high.pan == 127);
    const PlacedLevel low = placed_level(-33, 0, 0, 0, 4, 4);
    OA_CHECK(low.volume == 64);
    OA_CHECK(low.pan == 0);
    const PlacedLevel toward_zero = placed_level(-1, 0, 0, 0, 5, 1);
    OA_CHECK(toward_zero.volume == 64);
    OA_CHECK(toward_zero.pan == 38);
    const PlacedLevel wide = placed_level(79, 0, 0, 0, 5, 1);
    OA_CHECK(wide.volume == 127);
    OA_CHECK(wide.pan == 101);
    const PlacedLevel below = placed_level(100, 681, 100, 200, 40, 30);
    OA_CHECK(below.volume == 64);
    OA_CHECK(below.pan == 32);
}

void check_device() {
    Scene scene;
    scene.arm();
    scene.stage.open_result = 2;
    scene.state.sound_failed = 1;
    audio_report_init_failure(*scene.game, scene.state, scene.hooks);
    OA_CHECK(scene.stage.opens == 1);
    OA_CHECK(scene.stage.rate == 22050);
    OA_CHECK(scene.stage.bits == 16);
    OA_CHECK(scene.stage.channels == 2);
    OA_CHECK(scene.stage.window == 0xabc);
    OA_CHECK(scene.stage.music == 1);
    OA_CHECK(scene.stage.notices == 0);
    OA_CHECK(scene.stage.lookups.empty());
    OA_CHECK(scene.state.sound_failed == 1);

    Scene failed;
    failed.arm();
    failed.stage.open_result = 0;
    audio_report_init_failure(*failed.game, failed.state, failed.hooks);
    OA_CHECK(failed.state.sound_failed == 1);
    OA_CHECK(failed.stage.music == 0);
    OA_CHECK(failed.stage.lookups.size() == 2);
    OA_CHECK(failed.stage.lookups[0] == "SOUND_INIT_ERROR_MESSAGE");
    OA_CHECK(failed.stage.lookups[1] == "GENERIC_ERROR_TITLE");
    OA_CHECK(failed.stage.order.size() == 4);
    OA_CHECK(failed.stage.order[0] == "lookup");
    OA_CHECK(failed.stage.order[1] == "error");
    OA_CHECK(failed.stage.order[2] == "lookup");
    OA_CHECK(failed.stage.order[3] == "notice");
    OA_CHECK(failed.stage.notice_title == "Error");
    OA_CHECK(failed.stage.notice_body == "Cannot start sound. driver");
}

void check_play() {
    Scene scene;
    scene.arm();
    OA_CHECK(scene.play(2) == 9);
    OA_CHECK(scene.stage.plays == 1);
    OA_CHECK(scene.stage.sample == 0x55);
    OA_CHECK(scene.stage.volume == 127);
    OA_CHECK(scene.stage.pan == 32);
    OA_CHECK(scene.stage.priority == 4);
    OA_CHECK(scene.stage.flag == 0);
    OA_CHECK(scene.stage.cells == 1);
    OA_CHECK(scene.stage.cell_x == 6);
    OA_CHECK(scene.stage.cell_z == 12);

    Scene outside;
    outside.arm();
    outside.place.x = 741 << 16;
    outside.game->players[0].los_pitch = 32;
    outside.game->players[0].los_rows = 8;
    outside.sight.assign(256, 0);
    outside.sight[215] = 1;
    OA_CHECK(outside.play(2) == 9);
    OA_CHECK(outside.stage.volume == 64);
    OA_CHECK(outside.stage.pan == 96);
    OA_CHECK(outside.stage.cell_x == 46);

    Scene raised;
    raised.arm();
    raised.place.x = 32 << 16;
    raised.place.y = 64 << 16;
    raised.place.z = 32 << 16;
    raised.game->view_x = 32;
    raised.game->view_y = 32;
    raised.game->players[0].los_pitch = 4;
    raised.game->players[0].los_rows = 4;
    raised.sight.assign(16, 0);
    raised.sight[1] = 1;
    raised.sight[5] = 0;
    OA_CHECK(raised.play(2) == 9);
    OA_CHECK(raised.stage.volume == 127);
    OA_CHECK(raised.stage.pan == 32);

    Scene bytes;
    bytes.arm();
    bytes.settings.los_on = 1;
    bytes.sight[51] = 0;
    bytes.los[51] = 0;
    OA_CHECK(bytes.play(2) == 0);
    OA_CHECK(bytes.stage.plays == 0);
    bytes.los[51] = 2;
    OA_CHECK(bytes.play(2) == 9);
    OA_CHECK(bytes.stage.plays == 1);

    Scene hidden;
    hidden.arm();
    hidden.sight[51] = 0;
    OA_CHECK(hidden.play(2) == 0);
    OA_CHECK(hidden.stage.plays == 0);
    OA_CHECK(hidden.stage.cells == 1);

    Scene quiet;
    quiet.arm();
    quiet.game->sound_handle[2] = 0;
    OA_CHECK(quiet.play(2) == 0);
    OA_CHECK(quiet.stage.plays == 1);
    OA_CHECK(quiet.stage.sample == 0);

    Scene off;
    off.arm();
    off.stage.cell_result = 0;
    OA_CHECK(off.play(2) == 0);
    OA_CHECK(off.stage.plays == 0);
    OA_CHECK(off.stage.cell_x == 6);
    OA_CHECK(off.stage.cell_z == 12);
    off.place.x = -1;
    off.place.z = 0;
    OA_CHECK(off.play(2) == 0);
    OA_CHECK(off.stage.cell_x == 0);
    OA_CHECK(off.stage.cell_z == 0);
    off.place.x = -1048576;
    OA_CHECK(off.play(2) == 0);
    OA_CHECK(off.stage.cell_x == -1);

    Scene closed;
    closed.arm();
    closed.gate.armed = 0;
    OA_CHECK(closed.play(2) == 0);
    OA_CHECK(closed.stage.cells == 0);
    closed.gate.armed = 1;
    closed.gate.mark = 0;
    OA_CHECK(closed.play(2) == 0);
    OA_CHECK(closed.stage.cells == 0);
    closed.gate.mark = 1;
    closed.state.sound_failed = 1;
    OA_CHECK(closed.play(2) == 0);
    OA_CHECK(closed.stage.cells == 0);
    closed.state.sound_failed = 0;
    OA_CHECK(closed.play(0xffff) == 0);
    OA_CHECK(closed.play(1024) == 0);
    OA_CHECK(closed.play(-1) == 0);
    OA_CHECK(closed.stage.cells == 0);
}

void check_named() {
    Scene scene;
    scene.arm();
    put_key(*scene.game, 0, "");
    put_key(*scene.game, 1, "Unload");
    scene.game->sound_count = 2;
    scene.game->sound_handle[1] = 0x21;
    OA_CHECK(scene.named("uNLOAD") == 9);
    OA_CHECK(scene.stage.registers == 0);
    OA_CHECK(scene.stage.sample == 0x21);

    Scene empty;
    empty.arm();
    put_key(*empty.game, 0, "");
    put_key(*empty.game, 1, "Unload");
    empty.game->sound_count = 2;
    empty.game->sound_handle[0] = 0x10;
    empty.game->sound_handle[3] = 0x30;
    empty.stage.register_result = 3;
    OA_CHECK(empty.named("") == 9);
    OA_CHECK(empty.stage.registers == 1);
    OA_CHECK(empty.stage.sample == 0x30);

    Scene miss;
    miss.arm();
    miss.game->sound_handle[7] = 0x70;
    OA_CHECK(miss.named("horn") == 9);
    OA_CHECK(miss.stage.registers == 1);
    OA_CHECK(miss.stage.registered == "horn");
    OA_CHECK(miss.stage.sample == 0x70);

    Scene full;
    full.arm();
    full.stage.register_result = 0;
    full.game->sound_handle[0] = 0x10;
    OA_CHECK(full.named("horn") == 9);
    OA_CHECK(full.stage.registers == 1);
    OA_CHECK(full.stage.sample == 0x10);

    Scene filled;
    filled.arm();
    std::memset(filled.game->sound_key[0], 'A', OA_KINGDOMS_SOUND_NAME_BYTES);
    filled.game->sound_key[1][0] = 'B';
    filled.game->sound_count = 1;
    filled.game->sound_handle[0] = 0x40;
    char query[34];
    std::memset(query, 'A', 32);
    query[32] = 'Z';
    query[33] = '\0';
    OA_CHECK(filled.named(query) == 9);
    OA_CHECK(filled.stage.registers == 0);
    OA_CHECK(filled.stage.sample == 0x40);

    Scene last;
    last.arm();
    std::memset(last.game->sound_key[0], 'A', OA_KINGDOMS_SOUND_NAME_BYTES);
    last.game->sound_key[0][31] = 'B';
    last.game->sound_count = 1;
    last.game->sound_handle[7] = 0x70;
    char almost[33];
    std::memset(almost, 'A', 32);
    almost[32] = '\0';
    OA_CHECK(last.named(almost) == 9);
    OA_CHECK(last.stage.registers == 1);
    OA_CHECK(last.stage.sample == 0x70);

    Scene bound;
    bound.arm();
    put_key(*bound.game, 0, "no");
    put_key(*bound.game, 1, "yes");
    bound.game->sound_count = 1;
    bound.game->sound_handle[1] = 0x21;
    bound.game->sound_handle[5] = 0x50;
    bound.stage.register_result = 5;
    OA_CHECK(bound.named("yes") == 9);
    OA_CHECK(bound.stage.registers == 1);
    OA_CHECK(bound.stage.sample == 0x50);

    // A mark just past Z stays itself. It does not match the character
    // thirty-two places later.
    Scene mark;
    mark.arm();
    put_key(*mark.game, 0, "[");
    mark.game->sound_count = 1;
    mark.game->sound_handle[0] = 0x11;
    mark.game->sound_handle[4] = 0x44;
    mark.stage.register_result = 4;
    OA_CHECK(mark.named("{") == 9);
    OA_CHECK(mark.stage.registers == 1);
    OA_CHECK(mark.stage.sample == 0x44);
}

void check_handler() {
    Scene scene;
    scene.arm();
    OA_CHECK(load_handler_wave(nullptr, "a.wav", scene.hooks) == -1);
    OA_CHECK(scene.stage.loads == 0);
    Handler box{&scene.stage};
    OA_CHECK(load_handler_wave(&box, "a.wav", scene.hooks) == 42);
    OA_CHECK(scene.stage.loads == 1);
    OA_CHECK(scene.stage.load_receiver == &box);
    OA_CHECK(scene.stage.loaded == "a.wav");
}

void check_aborts() {
#ifndef _WIN32
    Scene scene;
    scene.arm();
    scene.hooks.open_device = nullptr;
    expect_abort("not implemented: open sound device", [&] {
        audio_report_init_failure(*scene.game, scene.state, scene.hooks);
    });

    scene.hooks = hooks_for(scene.stage);
    scene.hooks.start_music = nullptr;
    expect_abort("not implemented: start music", [&] {
        audio_report_init_failure(*scene.game, scene.state, scene.hooks);
    });

    scene.hooks = hooks_for(scene.stage);
    scene.stage.open_result = 0;
    scene.hooks.lookup_text = nullptr;
    expect_abort("not implemented: sound text", [&] {
        audio_report_init_failure(*scene.game, scene.state, scene.hooks);
    });

    scene.hooks = hooks_for(scene.stage);
    scene.hooks.device_error = nullptr;
    expect_abort("not implemented: device error", [&] {
        audio_report_init_failure(*scene.game, scene.state, scene.hooks);
    });

    scene.hooks = hooks_for(scene.stage);
    scene.hooks.show_notice = nullptr;
    expect_abort("not implemented: sound notice", [&] {
        audio_report_init_failure(*scene.game, scene.state, scene.hooks);
    });

    scene.stage.open_result = 1;
    scene.hooks = hooks_for(scene.stage);
    scene.hooks.cell_on_map = nullptr;
    expect_abort("not implemented: map cell", [&] { (void)scene.play(2); });

    scene.hooks = hooks_for(scene.stage);
    scene.game->periodic_seat = 11;
    expect_abort("not implemented: periodic seat", [&] { (void)scene.play(2); });

    scene.game->periodic_seat = 0;
    scene.settings.los_on = 0;
    expect_abort("not implemented: sight grid", [&] {
        (void)audio_play_positional(
            *scene.game,
            scene.settings,
            scene.gate,
            scene.state,
            scene.place,
            2,
            4,
            scene.view,
            nullptr,
            scene.los.data(),
            scene.hooks
        );
    });

    scene.settings.los_on = 1;
    expect_abort("not implemented: sight bytes", [&] {
        (void)audio_play_positional(
            *scene.game,
            scene.settings,
            scene.gate,
            scene.state,
            scene.place,
            2,
            4,
            scene.view,
            scene.sight.data(),
            nullptr,
            scene.hooks
        );
    });

    scene.settings.los_on = 0;
    scene.hooks.play_sample = nullptr;
    expect_abort("not implemented: play sample", [&] { (void)scene.play(2); });

    scene.hooks = hooks_for(scene.stage);
    scene.hooks.register_sound = nullptr;
    expect_abort("not implemented: register sound", [&] { (void)scene.named("horn"); });

    expect_abort("not implemented: sound name", [&] { (void)scene.named(nullptr); });

    scene.hooks.load_wave = nullptr;
    expect_abort("not implemented: handler load", [&] {
        (void)load_handler_wave(&scene.stage, "a.wav", scene.hooks);
    });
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

} // namespace

int main() {
    check_published();
    check_device();
    check_play();
    check_named();
    check_handler();
    check_aborts();
    check_shared();
    return oa::test::check_exit_status();
}
