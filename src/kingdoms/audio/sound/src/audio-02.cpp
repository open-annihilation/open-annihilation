// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opens the sound device, plays a sound at a map position, and loads a wave
// through the sound handler.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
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

const char* text_or_stop(const char* text, const char* name) {
    if (text == nullptr)
        not_implemented(name);
    return text;
}

} // namespace

std::span<const std::string_view> not_implemented_playback() noexcept {
    static constexpr std::string_view pending[] = {
        "find_sound", "play_sample", "mixer_evict_oldest_voice", "open_device"
    };
    return pending;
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
    std::string body = text_or_stop(
        need(hooks.lookup_text, "sound text")(hooks.context, "SOUND_INIT_ERROR_MESSAGE"),
        "sound text"
    );
    body += text_or_stop(need(hooks.device_error, "device error")(hooks.context), "device error");
    const char* title =
        text_or_stop(hooks.lookup_text(hooks.context, "GENERIC_ERROR_TITLE"), "sound text");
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
    std::span<const sim::map::MapPlot> plots,
    const uint16_t* sight,
    const uint8_t* los,
    const PlaybackHooks& hooks
) {
    if (index == missing_sound_index || gate.armed == 0 || gate.mark == 0 ||
        state.sound_failed != 0)
        return 0;
    if (static_cast<uint32_t>(index) >= OA_KINGDOMS_SOUND_SLOT_COUNT)
        not_implemented("audio_play_positional: sound table index");
    if (sim::map::map_plot_cell(game, plots, whole_cell(place.x), whole_cell(place.z)) == nullptr)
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
    if (static_cast<uint32_t>(view.width) * units_per_cell == 0)
        not_implemented("audio_play_positional: view width");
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
    std::span<const sim::map::MapPlot> plots,
    const uint16_t* sight,
    const uint8_t* los,
    const PlaybackHooks& hooks
) {
    if (name == nullptr)
        not_implemented("sound name");
    int32_t index = need(hooks.find_sound, "find_sound")(hooks.context, name);
    if (index == missing_sound_index)
        index = need(hooks.register_sound, "register sound")(hooks.context, name);
    return audio_play_positional(
        game, settings, gate, state, place, index, priority, view, plots, sight, los, hooks
    );
}

int32_t load_handler_wave(void* handler, const char* name, const PlaybackHooks& hooks) {
    if (handler == nullptr)
        return -1;
    return need(hooks.load_wave, "handler load")(handler, name);
}

} // namespace oa::kingdoms::audio::sound
