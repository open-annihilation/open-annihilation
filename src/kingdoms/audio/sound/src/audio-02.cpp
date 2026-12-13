// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opens the sound device, plays a sound at a map position, and loads a wave
// through the sound handler.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <string>

namespace oa::kingdoms::audio::sound {
namespace {

using oa::kingdoms::sim::visibility::local_seat_sees_point;
using oa::kingdoms::sim::visibility::MapPoint;
using oa::kingdoms::sim::visibility::world_short;

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

int32_t whole_cell(int32_t fixed) noexcept {
    const uint32_t bias = static_cast<uint32_t>(fixed >> 31) & cell_bias;
    const uint32_t sum = static_cast<uint32_t>(fixed) + bias;
    return static_cast<int32_t>(sum) >> cell_shift;
}

unsigned char fold_letter(unsigned char letter) noexcept {
    if (letter >= 'A' && letter <= 'Z')
        return static_cast<unsigned char>(letter + ('a' - 'A'));
    return letter;
}

bool same_key(const char* key, const char* name) noexcept {
    for (int32_t i = 0; i < OA_KINGDOMS_SOUND_NAME_BYTES; ++i) {
        const unsigned char left = fold_letter(static_cast<unsigned char>(key[i]));
        const unsigned char right = fold_letter(static_cast<unsigned char>(name[i]));
        if (left != right)
            return false;
        if (left == 0)
            return true;
    }
    return true;
}

int32_t find_sound_key(const KingdomsGame& game, const char* name) noexcept {
    for (int32_t index = 0; index < game.sound_count; ++index) {
        const char* key = game.sound_key[index];
        if (key[0] == '\0')
            continue;
        if (same_key(key, name))
            return index;
    }
    return missing_sound_index;
}

const char* text_or_stop(const char* text, const char* name) {
    if (text == nullptr)
        not_implemented(name);
    return text;
}

} // namespace

std::span<const std::string_view> not_implemented_playback() noexcept {
    return {};
}

void audio_report_init_failure(
    const KingdomsGame& game, PlaybackState& state, const PlaybackHooks& hooks
) {
    const int32_t opened = need(hooks.open_device, "open sound device")(
        hooks.context, device_sample_rate, device_bits, device_channels, game.window
    );
    if (opened != 0) {
        need(hooks.start_music, "start music")(hooks.context);
        return;
    }
    state.sound_failed = 1;
    const char* message = text_or_stop(
        need(hooks.lookup_text, "sound text")(hooks.context, "SOUND_INIT_ERROR_MESSAGE"),
        "sound text"
    );
    const char* error =
        text_or_stop(need(hooks.device_error, "device error")(hooks.context), "device error");
    const char* title =
        text_or_stop(hooks.lookup_text(hooks.context, "GENERIC_ERROR_TITLE"), "sound text");
    const std::string body = std::string(message) + error;
    need(hooks.show_notice, "sound notice")(hooks.context, title, body.c_str());
}

int32_t audio_play_positional(
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const SoundGate& gate,
    const PlaybackState& state,
    const SoundPlace& place,
    int32_t index,
    int32_t priority,
    ViewCells view,
    const uint16_t* sight,
    const uint8_t* los,
    const PlaybackHooks& hooks
) {
    if (index == missing_sound_index ||
        static_cast<uint32_t>(index) >= OA_KINGDOMS_SOUND_SLOT_COUNT || gate.armed == 0 ||
        gate.mark == 0 || state.sound_failed != 0)
        return 0;
    if (need(hooks.cell_on_map, "map cell")(
            hooks.context, whole_cell(place.x), whole_cell(place.z)
        ) == 0)
        return 0;
    if (game.periodic_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("periodic seat");
    const KingdomsPlayer& seat = game.players[game.periodic_seat];
    if (settings.los_on == 0) {
        if (sight == nullptr)
            not_implemented("sight grid");
    } else if (los == nullptr) {
        not_implemented("sight bytes");
    }
    const MapPoint point{place.x, place.y, place.z};
    if (!local_seat_sees_point(seat, point, settings, sight, los, game.periodic_seat))
        return 0;
    const int32_t x = static_cast<int32_t>(world_short(place.x));
    const int32_t z = static_cast<int32_t>(world_short(place.z));
    const PlacedLevel level = placed_level(x, z, game.view_x, game.view_y, view.width, view.height);
    return need(hooks.play_sample, "play sample")(
        hooks.context, game.sound_handle[index], level.volume, priority, level.pan, play_once
    );
}

int32_t play_named_at(
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const SoundGate& gate,
    const PlaybackState& state,
    const SoundPlace& place,
    const char* name,
    int32_t priority,
    ViewCells view,
    const uint16_t* sight,
    const uint8_t* los,
    const PlaybackHooks& hooks
) {
    if (name == nullptr)
        not_implemented("sound name");
    int32_t index = find_sound_key(game, name);
    if (index == missing_sound_index)
        index = need(hooks.register_sound, "register sound")(hooks.context, name);
    return audio_play_positional(
        game, settings, gate, state, place, index, priority, view, sight, los, hooks
    );
}

int32_t load_handler_wave(void* handler, const char* name, const PlaybackHooks& hooks) {
    if (handler == nullptr)
        return -1;
    return need(hooks.load_wave, "handler load")(handler, name);
}

} // namespace oa::kingdoms::audio::sound
