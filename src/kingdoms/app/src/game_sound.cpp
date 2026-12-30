// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "game_sound.hpp"

#include "oa/audio/game_audio.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/base/text/variant_path.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/ui/toolkit/controls.hpp"

#ifdef OA_KINGDOMS_AUDIO
#include "loading.hpp"
#include "score.hpp"
#include "oa/base/text/encoding.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/audio/sdl_audio.hpp"
#endif

#include <algorithm>
#include <utility>

namespace oa::kingdoms::app {
namespace sound = audio::sound;
namespace output = oa::audio;

struct GameSound::Device {
    const AssetStore& files;
    std::string language;
    output::game_audio::ChannelRegistry channels;
#ifdef OA_KINGDOMS_AUDIO
    std::unique_ptr<output::SdlAudioDevice, decltype(&output::sdl_audio_device_destroy)> sink{
        output::sdl_audio_device_create(), output::sdl_audio_device_destroy
    };
    std::unique_ptr<Score> score{};
#endif

    /// Keeps one loader for the interface's channel references.
    Device(const AssetStore& assets, const platform::Options& options, GameSound& owner)
        : files(assets), language(options.language()),
          channels(
              OA_KINGDOMS_SOUND_CHANNELS,
              "sounds\\",
              {
                  &owner,
                  [](void* p, const char* path) {
                      return static_cast<int32_t>(
                          output::mixer_load_sample(static_cast<GameSound*>(p)->mixer, path)
                      );
                  },
                  [](void* p, int32_t sample) {
                      output::mixer_release_sample(
                          static_cast<GameSound*>(p)->mixer, static_cast<uint32_t>(sample)
                      );
                  },
                  [](void* p,
                     int32_t sample,
                     int32_t level,
                     int32_t priority,
                     int32_t pan,
                     uint8_t repeat) {
                      return static_cast<GameSound*>(p)->play(
                          static_cast<uint32_t>(sample), level, priority, pan, repeat
                      );
                  },
              },
              sound::channel_play_params
          ) {}
};

GameSound::GameSound() {
    output::mixer_init(mixer);
}

GameSound::~GameSound() {
    if (device_) {
#ifdef OA_KINGDOMS_AUDIO
        device_->score.reset();
#endif
        device_->channels.clear();
        output::mixer_stop_voices(mixer);
        output::mixer_teardown(mixer);
        device_.reset();
        output::sound_output().stop();
    }
}

void GameSound::open(
    const KingdomsGame& game, const AssetStore& files, const platform::Options& options
) {
#ifdef OA_KINGDOMS_AUDIO
    if (device_)
        return;

    struct Startup {
        GameSound& owner;
        const AssetStore& files;
        const platform::Options& options;
        InterfaceLabels labels{};
        std::string error{};
        std::string text{};
    } startup{*this, files, options};

    sound::PlaybackHooks hooks{};
    hooks.context = &startup;
    hooks.open_device =
        [](void* context, uint32_t rate, uint16_t bits, uint16_t channels, uint32_t) -> int32_t {
        auto& request = *static_cast<Startup*>(context);
        if (!output::sound_output().start(request.error))
            return 0;
        auto& owner = request.owner;
        owner.device_ = std::make_unique<Device>(request.files, request.options, owner);
        auto& target = owner.mixer;
        target.sink = output::sdl_audio_sink(owner.device_->sink.get());
        target.files.context = owner.device_.get();
        target.files.load = [](void* p, const char* path, std::vector<uint8_t>* bytes) {
            auto data = static_cast<Device*>(p)->files.read_if_present(path);
            if (!data)
                return false;
            *bytes = std::move(data->bytes);
            return true;
        };
        output::mixer_init(target);
        output::mixer_reset_voices(target, sound::wave_device_voice_rules);
        if (output::mixer_open_device(target, {rate, bits, channels}))
            return 1;
        request.error = output::sound_output().last_error();
        target.sink = {};
        target.files = {};
        owner.device_.reset();
        output::sound_output().stop();
        return 0;
    };
    hooks.start_music = [](void* context) {
        auto& request = *static_cast<Startup*>(context);
        request.owner.device_->score = std::make_unique<Score>(request.files, request.owner.mixer);
        request.owner.apply(request.options);
    };
    hooks.lookup_text = [](void* context, const char* key) {
        auto& request = *static_cast<Startup*>(context);
        if (!data::languages::load_translation_table(
                &request.labels, request.files, request.options.language().c_str()
            ))
            return key;
        const char* words = data::languages::translate(&request.labels, key);
        if (ui::language::modern_fonts_shown())
            return words;
        request.text.clear();
        for (const auto byte : std::string_view(words))
            base::text::append_utf8(
                request.text, base::text::code_page_character(static_cast<uint8_t>(byte))
            );
        return request.text.c_str();
    };
    hooks.device_error = [](void* context) {
        return static_cast<Startup*>(context)->error.c_str();
    };
    hooks.show_notice = [](void* context, const char* title, const char* message) {
        auto& owner = static_cast<Startup*>(context)->owner;
        owner.error_title = title;
        owner.error_message = message;
    };
    playback = {};
    sound::audio_report_init_failure(game, playback, hooks);
#else
    (void)game;
    (void)files;
    (void)options;
#endif
}

void GameSound::apply(const platform::Options& options) {
#ifdef OA_KINGDOMS_AUDIO
    if (!device_ || !device_->score)
        return;
    constexpr uint32_t default_effects = 32;
    constexpr uint32_t maximum_effects = 64;
    constexpr unsigned wave_shift = 10;
    constexpr uint32_t default_music = 64;
    constexpr uint32_t maximum_music = 127;
    const auto volume =
        options.clamped_dword("SoundOptions", "SoundVolume", 0, maximum_effects, default_effects);
    gate = {
        static_cast<int32_t>(volume),
        static_cast<uint8_t>(options.flag("SoundOptions", "SoundMode", true))
    };
    speech = options.flag("SoundOptions", "SpeechFXOn", true);
    output::mixer_set_wave_out_volume(mixer, static_cast<int32_t>(volume << wave_shift));
    device_->score->volume(
        static_cast<int32_t>(
            options.clamped_dword("MusicOptions", "MusicVolume", 0, maximum_music, default_music)
        )
    );
    device_->score->enable(options.flag("MusicOptions", "MusicOn", true));
#else
    (void)options;
#endif
}

void GameSound::set_language(const std::string& word) {
    if (device_)
        device_->language = word;
}

void GameSound::button(const char* file) {
    if (!file || !gate.armed || !gate.mark)
        return;
    const auto slot = device_->channels.find_or_claim(file);
    if (slot < 0)
        return;
    device_->channels.play(slot);
    // One reference per name lasts until the last menu closes.
    if (device_->channels.use_count(slot) > 1)
        device_->channels.release(slot);
}

std::string press_sound(const formats::gui::Widget& control) {
    constexpr auto slot = static_cast<std::size_t>(oa::ui::toolkit::ops::face::press_sound);
    return slot < control.sounds.size() ? control.sounds[slot].name.text : std::string{};
}

void GameSound::press(const formats::gui::Widget& control) {
    if (const auto file = press_sound(control); !file.empty())
        button(file.c_str());
}

uint32_t GameSound::load(const char* name) {
    if (!device_)
        return 0;
    char path[260]{};
    base::text::build_variant_path(
        path, "sounds", name, "WAV", device_->language.c_str(), [this](const char* candidate) {
            return device_->files.provided_above_pack_layer(candidate);
        }
    );
    return output::mixer_load_sample(mixer, path);
}

int32_t
GameSound::play(uint32_t sample, int32_t level, int32_t priority, int32_t pan, uint8_t repeat) {
    return output::mixer_play_voice(mixer, sample, level, nullptr, repeat != 0, priority, pan);
}

void GameSound::update() {
    output::mixer_collect_finished(mixer);
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->update();
#endif
}

void GameSound::play_out() {
#ifdef OA_KINGDOMS_AUDIO
    if (!device_)
        return;
    output::wait_for_menu_sound([this] {
        output::mixer_collect_finished(mixer);
        return std::ranges::any_of(mixer.voices, [](const auto& voice) {
            return voice.buffer != oa::audio::no_buffer && voice.repeating == 0;
        });
    });
#endif
}

void GameSound::prepare_menu() {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->prepare_menu();
#endif
}

void GameSound::menu() {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->menu();
#endif
}

void GameSound::battle(const audio::music::MusicPlayer& tracks) {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->battle(tracks);
#else
    (void)tracks;
#endif
}

void GameSound::play_track(const KingdomsGame& game, const ui::console::CommandLine& line) {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->play_track(game, line);
#else
    (void)game;
    (void)line;
#endif
}

void GameSound::focus(bool focused) {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->hold(!focused);
#else
    (void)focused;
#endif
}

void GameSound::pause(bool paused) {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        device_->score->pause(paused);
#else
    (void)paused;
#endif
}

std::string_view GameSound::track() const {
#ifdef OA_KINGDOMS_AUDIO
    if (device_ && device_->score)
        return device_->score->track();
#endif
    return {};
}
} // namespace oa::kingdoms::app
