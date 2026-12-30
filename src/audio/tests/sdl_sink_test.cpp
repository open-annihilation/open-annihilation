// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "audio_test_support.hpp"
#include "oa/audio/mixer.hpp"
#include "oa/audio/sdl_audio.hpp"
#include "oa/audio/sound_output.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace oa::audio;
using audio_test::require;

/// A device that plays at another rate than the mix keeps its own, and takes the mix converted.
void device_keeps_its_rate() {
    const SDL_AudioSpec native{SDL_AUDIO_S16LE, 2, 48000};
    const SDL_AudioDeviceID other = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &native);
    require(other != 0, "a device at 48000 Hz");
    auto& output = sound_output();
    std::string error;
    require(output.start(error), "output start");
    auto stream = output.open_stream({SampleFormat::s16, 2, 44100}, nullptr, nullptr, error);
    require(stream != nullptr, "output stream");
    const std::vector<int16_t> samples(2 * 441, 1000);
    require(stream->put(samples.data(), 4 * 441) && stream->resume(), "output samples");
    const uint64_t began = SDL_GetTicks();
    while (stream->queued_bytes() + stream->available_bytes() > 0 && SDL_GetTicks() - began < 5000)
        SDL_Delay(1);
    require(stream->queued_bytes() + stream->available_bytes() == 0, "samples played");
    const std::string log = output.take_log();
    require(log.find("at 48000 Hz") != std::string::npos, "the device's rate");
    require(log.find("16 bits at 44100 Hz") != std::string::npos, "the mix's rate");
    stream.reset();
    output.stop();
    SDL_CloseAudioDevice(other);
}

int main() {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    require(SDL_Init(SDL_INIT_AUDIO), "SDL audio init");
    device_keeps_its_rate();
    SdlAudioDevice* device = sdl_audio_device_create();
    auto mixer = std::make_unique<Mixer>();
    mixer->sink = sdl_audio_sink(device);
    mixer_init(*mixer);
    require(mixer_open_device(*mixer, PcmFormat{11025, 16, 2}), "open");

    std::vector<uint8_t> pcm(2048, 0x80);
    auto cursor = wave_cursor(pcm.data(), static_cast<uint32_t>(pcm.size()));
    const SampleId sample = mixer_create_sample(*mixer, cursor, 2048, PcmFormat{11025, 8, 1});
    require(sample != no_sample, "sample");
    require(mixer_play_sample(*mixer, sample, volume_near, nullptr), "play");
    require(mixer_play_sample(*mixer, sample, volume_far, nullptr), "duplicate play");
    require(mixer->voice_count == 2, "two voices");
    require(!mixer_set_wave_out_volume(*mixer, 0x8000), "master volume");
    mixer_stop_voices(*mixer);
    mixer_teardown(*mixer);
    sdl_audio_device_destroy(device);
    SDL_Quit();
    return 0;
}
