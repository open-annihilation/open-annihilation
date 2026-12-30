// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "score.hpp"

#include "oa/audio/sdl_music.hpp"
#include "oa/base/text/variant_path.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>

namespace oa::kingdoms::app {
namespace {

namespace music = audio::music;
namespace output = oa::audio;

constexpr oa_ref32 active_player = 1;
constexpr int32_t stream_playing = 4;
constexpr int32_t maximum_level = 127;
constexpr int32_t stream_track = output::music_disc_first_audio_track;
constexpr int32_t end_of_track = stream_track + 1;

/// Maps the playlist's own level to the mixer's full stereo range.
int32_t line_level(int32_t level) {
    const auto value = static_cast<uint32_t>(std::clamp(level, 0, maximum_level));
    return static_cast<int32_t>(value * output::max_device_volume / maximum_level);
}

} // namespace

struct Score::State {
    const AssetStore& assets;
    output::Mixer& mixer;
    music::MusicPlayer player{};
    music::PlaybackHooks hooks{};
    music::StreamCallback finished{};
    output::SdlMusicDevice* device{};
    std::string path{};
    bool held{};
    // Each menu construction continues the session's numbered draws.
    uint32_t menu_seed{1};

    /// Binds the only active stream to the player's callbacks.
    State(const AssetStore& files, output::Mixer& target) : assets(files), mixer(target) {
        hooks.context = this;
        hooks.files = &assets;
        hooks.resolve = [](void* context, oa_ref32) -> music::MusicPlayer& {
            return static_cast<State*>(context)->player;
        };
        hooks.variant = [](void*) -> const char* { return nullptr; };
        hooks.build_path = [](void* context,
                              const char* variant,
                              std::span<char> result,
                              const char* directory,
                              const char* stem,
                              const char* extension) {
            base::text::build_variant_path(
                result, directory, stem, extension, variant, [context](const char* candidate) {
                    return static_cast<State*>(context)->assets.loose_file(candidate).has_value();
                }
            );
        };
        hooks.open = [](void* context, oa_ref32, const char* name, int32_t) -> oa_ref32 {
            try {
                return static_cast<State*>(context)->open(name);
            } catch (const std::runtime_error&) {
                // A mission can name a path outside the installation.
                return 0;
            }
        };
        hooks.close = [](void* context, oa_ref32) { static_cast<State*>(context)->close(); };
        hooks.start = [](void* context, oa_ref32) {
            auto& self = *static_cast<State*>(context);
            auto& line = self.mixer.music;
            output::mixer_set_music_volume(
                self.mixer, line_level(self.player.stream_volume), false
            );
            line.play(line.context, stream_track, end_of_track);
        };
        hooks.level = [](void* context, oa_ref32, int32_t level) {
            output::mixer_set_music_volume(
                static_cast<State*>(context)->mixer, line_level(level), false
            );
        };
        hooks.status = [](void* context, oa_ref32) {
            const auto& line = static_cast<State*>(context)->mixer.music;
            return line.is_playing(line.context) ? stream_playing : 0;
        };
        hooks.pause = [](void* context, oa_ref32, int32_t paused) {
            const auto& line = static_cast<State*>(context)->mixer.music;
            if (paused)
                line.pause(line.context);
            else
                line.resume(line.context, end_of_track);
        };
        hooks.on_end = [](void* context, oa_ref32 stream, music::StreamCallback callback) {
            static_cast<State*>(context)->finished = stream ? callback : nullptr;
        };
        music::music_load_track(player, active_player, hooks);
        music::music_shuffle_numbers(player, nullptr, menu_seed);
    }

    /// Offers the exact selected file to the shared decoder as a single playback range.
    oa_ref32 open(const char* name) {
        const auto file = assets.loose_file(name);
        if (!file)
            return 0;
        output::MusicDisc disc;
        disc.tracks.resize(stream_track);
        disc.tracks.push_back(*file);
        disc.track_count = stream_track;
        device = output::sdl_music_device_create(std::move(disc));
        if (!device)
            return 0;
        mixer.music = output::sdl_music_device(device);
        if (!mixer.music.open(device)) {
            close();
            return 0;
        }
        // Changing tracks must not replace the wave level saved at startup.
        const auto saved = mixer.saved_wave_out_volume;
        output::mixer_init_volume_devices(mixer);
        mixer.saved_wave_out_volume = saved;
        output::sdl_music_device_hold(device, held);
        path = name;
        return stream_track;
    }

    /// Releases the current range and cancels its completion notification.
    void close() {
        finished = nullptr;
        mixer.music = {};
        mixer.aux_device = output::no_device;
        output::sdl_music_device_destroy(device);
        device = nullptr;
        path.clear();
    }

    /// Arms the new list only when music is enabled.
    void start() {
        if (player.music_enabled) {
            music::music_set_enabled(player, player.music_enabled, hooks);
            music::music_pump_stream(player, hooks);
        }
    }
};

Score::Score(const AssetStore& assets, output::Mixer& mixer)
    : state_(std::make_unique<State>(assets, mixer)) {
}

Score::~Score() {
    music::music_stop_stream(state_->player, state_->hooks);
}

void Score::prepare_menu() {
    auto& state = *state_;
    data::defs_misc::InterfaceMusic list;
    if (const auto file = state.assets.read_if_present("gamedata/interface.tdf");
        file && !file->bytes.empty()) {
        const std::string_view text(
            reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()
        );
        (void)data::defs_misc::read_interface_music(text, &list);
    }
    list.tracks.push_back(0);
    music::music_shuffle_numbers(state.player, list.tracks.data(), state.menu_seed);
}

void Score::menu() {
    music::music_stop_stream(state_->player, state_->hooks);
    state_->start();
}

void Score::battle(const music::MusicPlayer& shuffled) {
    auto& state = *state_;
    music::music_stop_stream(state.player, state.hooks);
    state.player.count = shuffled.count;
    state.player.numbered = shuffled.numbered;
    std::memcpy(state.player.numbers, shuffled.numbers, sizeof shuffled.numbers);
    std::memcpy(state.player.names, shuffled.names, sizeof shuffled.names);
    state.start();
}

void Score::play_track(const KingdomsGame& game, const ui::console::CommandLine& line) {
    auto hooks = state_->hooks;
    hooks.token_int = [](void*, void* text, int32_t index, int32_t fallback) {
        return ui::console::console_get_token_int(
            *static_cast<const ui::console::CommandLine*>(text), index, fallback
        );
    };
    auto tokens = line;
    music::music_open_track(game, &tokens, hooks);
}

void Score::update() {
    auto& state = *state_;
    if (state.finished && output::sdl_music_device_poll_complete(state.device))
        state.finished(state.hooks, state.player.stream);
}

void Score::hold(bool held) {
    state_->held = held;
    output::sdl_music_device_hold(state_->device, held);
}

void Score::pause(bool paused) {
    music::music_set_paused(state_->player, paused, state_->hooks);
}

void Score::volume(int32_t level) {
    music::music_set_volume(state_->player, level, state_->hooks);
}

void Score::enable(bool enabled) {
    auto& state = *state_;
    if (enabled == (state.player.music_enabled != 0))
        return;
    music::music_set_enabled(state.player, enabled, state.hooks);
    if (enabled && !state.player.stream)
        music::music_pump_stream(state.player, state.hooks);
}

std::string_view Score::track() const noexcept {
    return state_->path;
}

} // namespace oa::kingdoms::app
