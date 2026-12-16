// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match sounds, unit script requests and wave output state.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/sim/selection_shared.hpp"

namespace oa::kingdoms::audio::sound {
namespace {

constexpr int32_t idle_priority = 4;
constexpr int32_t no_selection = -1;
constexpr int32_t first_serial = 1;
constexpr int32_t centre_pan = 64;
constexpr uint32_t priority_mask = 7;
constexpr int32_t global_priority = 7;
constexpr int32_t last_screen_priority = 1;
constexpr uint32_t repeat_bit = 5;
constexpr uint32_t repeat_mask = 1;

} // namespace

int32_t audio_available_voices(const oa::audio::Mixer& mixer) noexcept {
    const uint32_t available = static_cast<uint32_t>(oa::audio::mixer_voice_limit(mixer)) -
                               static_cast<uint32_t>(mixer.voice_count);
    const auto remaining = static_cast<int32_t>(available);
    return remaining < 0 ? 0 : remaining;
}

void audio_wave_out_device_count(WaveDevice& device, oa::audio::Mixer& mixer) {
    if (mixer.sink.wave_out_count == nullptr)
        not_implemented("wave_out_count");
    device.output_count = mixer.sink.wave_out_count(mixer.sink.context);
    mixer.wave_out_count = device.output_count;
    if (device.output_count > 0 && mixer.sink.get_wave_out_volume == nullptr)
        not_implemented("get_wave_out_volume");
    device.saved_volume = oa::audio::mixer_wave_out_volume(mixer);
    mixer.saved_wave_out_volume = device.saved_volume;
}

WaveDevice* audio_init_wave_device(WaveDevice& device, oa::audio::Mixer& mixer) {
    device.startup_failed = 0;
    device.started = 0;
    device.driver = 0;
    device.stream = 0;
    device.music_started = 0;
    audio_wave_out_device_count(device, mixer);
    oa::audio::mixer_set_voice_limit(mixer, oa::audio::default_voice_limit);
    device.voice_limit = oa::audio::mixer_voice_limit(mixer);
    device.voice_count = 0;
    device.voice_serial = first_serial;
    mixer.voice_count = 0;
    mixer.voice_serial = first_serial;
    for (size_t i = 0; i < oa::audio::voice_slots; ++i) {
        WaveVoice& voice = device.voices[i];
        voice.sample = 0;
        voice.copy = 0;
        voice.repeating = 0;
        voice.priority = idle_priority;
        voice.stamp = 0;
        mixer.voices[i] = {};
        mixer.voices[i].priority = idle_priority;
    }
    device.initial_selection = no_selection;
    return &device;
}

void audio_free_sample_record(
    const WaveDevice& device, oa::audio::Mixer& mixer, oa::audio::SampleId sample
) {
    if (device.startup_failed == 0)
        oa::audio::mixer_release_sample(mixer, sample);
}

int32_t audio_play_world_sound(
    const SoundPlayback& playback, int32_t index, int32_t priority, uint32_t repeat, int32_t volume
) {
    if (index == missing_sound_index)
        return 0;
    if (static_cast<uint32_t>(index) >= OA_KINGDOMS_SOUND_SLOT_COUNT)
        not_implemented("audio_play_world_sound: sound table index");
    const oa_ref32 sample = playback.game.sound_handle[index];
    if (playback.gate.armed == 0 || playback.gate.mark == 0 || playback.state.sound_failed != 0)
        return 0;
    if (playback.hooks.play_sample == nullptr)
        not_implemented("play_sample");
    return playback.hooks.play_sample(
        playback.hooks.context, sample, volume, priority, centre_pan, static_cast<uint8_t>(repeat)
    );
}

int32_t audio_play_named_sound(
    const SoundPlayback& playback,
    const char* name,
    int32_t priority,
    uint32_t repeat,
    int32_t volume
) {
    if (name == nullptr)
        not_implemented("sound name");
    const PlaybackHooks& hooks = playback.hooks;
    if (hooks.find_sound == nullptr)
        not_implemented("find_sound");
    int32_t index = hooks.find_sound(hooks.context, name);
    if (index == missing_sound_index) {
        if (hooks.register_sound == nullptr)
            not_implemented("register_sound");
        index = hooks.register_sound(hooks.context, name);
    }
    return audio_play_world_sound(playback, index, priority, repeat, volume);
}

int32_t audio_play_positional_sound(
    const SoundPlayback& playback,
    const KingdomsUnit* unit,
    const char* name,
    uint32_t flags,
    std::span<const uint16_t> visible,
    const oa::audio::Mixer& mixer,
    const UnitSoundHooks& hooks
) {
    const auto priority = static_cast<int32_t>(flags & priority_mask);
    if (priority == global_priority) {
        const uint32_t repeat = (flags >> repeat_bit) & repeat_mask;
        (void)audio_play_named_sound(playback, name, priority, repeat, volume_in_view);
        return 0;
    }
    const KingdomsGame& game = playback.game;
    if (unit == nullptr)
        not_implemented("sound unit");
    if (game.periodic_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("periodic seat");
    if (hooks.unit_in_sight == nullptr)
        not_implemented("unit_in_sight");
    if (hooks.unit_in_sight(hooks.context, game.players[game.periodic_seat], *unit) == 0)
        return 0;
    if (priority <= last_screen_priority) {
        if (!oa::sim::selection_shared::id_listed(
                visible.data(),
                game.hot_index,
                static_cast<uint32_t>(visible.size()),
                unit->slot_index
            ))
            return 0;
        if (!audio_available_voices(mixer))
            return 0;
    }
    const SoundPlace place{unit->pos_x, unit->pos_y, unit->pos_z};
    (void)play_named_at(
        game,
        playback.settings,
        playback.gate,
        playback.state,
        place,
        name,
        priority,
        playback.view,
        playback.plots,
        playback.sight,
        playback.los,
        playback.hooks
    );
    return 0;
}

} // namespace oa::kingdoms::audio::sound
