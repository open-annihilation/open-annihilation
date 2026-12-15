// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/audio/music.hpp"

#include "oa/audio/mixer.hpp"
#include "oa/base/rand15.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace oa::kingdoms::audio::music {
namespace {

constexpr int32_t enable_music = 1;
constexpr int32_t armed = 1;
constexpr int32_t playlist_mode = 2;
constexpr int32_t initial_volume = 64;
constexpr unsigned wave_shift = 10;
constexpr int32_t random_range = 32768;

/// Requires the operation at the point it is used.
template <class Function>
Function required(Function function, const char* name) noexcept {
    if (!function)
        not_implemented(name);
    return function;
}

/// Resolves the sound device through the owner of the match.
MusicPlayer& resolve(const PlaybackHooks& hooks, oa_ref32 reference) noexcept {
    return required(hooks.resolve, "resolve music player")(hooks.context, reference);
}

/// Advances whichever player is active when the notification arrives.
void stream_finished(const PlaybackHooks& hooks, oa_ref32) noexcept {
    music_pump_stream(resolve(hooks, hooks.active), hooks);
}

/// Resolves both numbered files and the directory search pattern.
void music_path(std::span<char> path, const char* stem, const PlaybackHooks& hooks) noexcept {
    const char* variant = required(hooks.variant, "variant")(hooks.context);
    required(hooks.build_path, "vfs_build_variant_path")(
        hooks.context, variant, path, "Music", stem, "WAV"
    );
}

/// Increments a signed track number with 32-bit wrap.
int32_t next_index(int32_t current) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(current) + 1u);
}

/// Draws over the original list until a slot is still occupied.
int32_t draw_slot(int32_t count, uint32_t& random_state, auto occupied) noexcept {
    int32_t slot;
    do {
        const int64_t draw = oa::base::rand15::rand15_step(&random_state);
        slot = static_cast<int32_t>(draw * count / random_range);
    } while (!occupied(slot));
    return slot;
}

/// Keeps the menu selection alive until the file has closed.
struct MenuDocument : data::tdf::reader::DefinitionDocument {
    data::defs_misc::InterfaceMusic music{};
};

} // namespace

void music_open_track(const KingdomsGame& game, void* tokens, const PlaybackHooks& hooks) noexcept {
    constexpr int32_t track_argument = 1;
    constexpr int32_t missing_track = 0;
    const auto number = required(hooks.token_int, "console_get_token_int")(
        hooks.context, tokens, track_argument, missing_track
    );
    music_select_track(resolve(hooks, game.mission_object), number, hooks);
}

void music_load_interface_tracks(
    std::span<uint8_t, OA_KINGDOMS_MUSIC_TRACK_COUNT> tracks, const InterfaceHooks& hooks
) noexcept {
    MenuDocument document;
    constexpr size_t path_capacity = 256;
    char path[path_capacity]{};
    const char* variant = required(hooks.variant, "variant")(hooks.context);
    required(hooks.build_path, "vfs_build_variant_path")(
        hooks.context, variant, std::span<char>(path), "gamedata", "interface", "TDF"
    );
    auto file = hooks.file;
    file.describe = [](void*,
                       data::tdf::reader::DefinitionDocument& target,
                       void* bytes,
                       int32_t size,
                       int32_t,
                       const char*) {
        const std::string_view text(static_cast<const char*>(bytes), static_cast<size_t>(size));
        auto& menu = static_cast<MenuDocument&>(target);
        (void)data::defs_misc::read_interface_music(text, &menu.music);
    };
    constexpr uint32_t archived = 0;
    if (!data::tdf::reader::open_path(document, path, archived, file) || !document.music.listed)
        return;

    const auto& numbers = document.music.tracks;
    *std::copy(numbers.begin(), numbers.end(), tracks.begin()) = 0;
}

void music_pause_stream(
    const KingdomsGame& game, int32_t resume, const PlaybackHooks& hooks
) noexcept {
    if (game.mission_object != 0)
        music_set_paused(resolve(hooks, game.mission_object), resume == 0, hooks);
}

void music_start_track(
    const KingdomsGame& game,
    uint8_t enabled,
    int32_t music_volume,
    int32_t sound_volume,
    oa::audio::Mixer& mixer,
    const PlaybackHooks& hooks
) noexcept {
    if (!enabled || music_stream_status(resolve(hooks, game.mission_object), hooks))
        return;
    music_set_enabled(resolve(hooks, game.mission_object), enable_music, hooks);
    music_set_volume(resolve(hooks, game.mission_object), music_volume, hooks);
    const uint32_t wave = static_cast<uint32_t>(sound_volume) << wave_shift;
    oa::audio::mixer_set_wave_out_volume(mixer, static_cast<int32_t>(wave));
    music_pump_stream(resolve(hooks, game.mission_object), hooks);
}

int32_t music_load_track(MusicPlayer& player, oa_ref32 self, PlaybackHooks& hooks) noexcept {
    if (player.music_started)
        return 1;
    if (player.startup_failed)
        return 0;

    hooks.active = self;
    std::fill(std::begin(player.numbers), std::end(player.numbers), 0);
    player.current = 0;
    player.music_tail = 0;
    player.mode = playlist_mode;
    player.music_state = 0;
    music_query_player(player, hooks);
    player.music_started = 1;
    player.stream = 0;
    player.stream_volume = initial_volume;
    music_set_enabled(player, enable_music, hooks);
    return 1;
}

void music_close_stream(MusicPlayer& player, const PlaybackHooks& hooks) noexcept {
    if (!player.stream)
        return;
    required(hooks.close, "close_stream")(hooks.context, player.stream);
    player.stream = 0;
    player.music_state = 0;
}

void music_set_enabled(MusicPlayer& player, int32_t enabled, const PlaybackHooks& hooks) noexcept {
    player.music_enabled = enabled;
    if (!enabled) {
        music_stop_stream(player, hooks);
        player.music_state = 0;
    } else {
        player.music_state = armed;
    }
}

int32_t music_query_player(MusicPlayer& player, const PlaybackHooks& hooks) noexcept {
    char path[OA_KINGDOMS_MUSIC_TRACK_BYTES]{};
    music_path(path, "*", hooks);
    player.count = required(hooks.files, "music files")->count_entries(path, false);
    return player.count;
}

int32_t
music_select_track(MusicPlayer& player, int32_t number, const PlaybackHooks& hooks) noexcept {
    char stem[OA_KINGDOMS_MUSIC_TRACK_BYTES]{};
    std::snprintf(stem, sizeof stem, "Track%d", static_cast<int>(number));
    char path[OA_KINGDOMS_MUSIC_TRACK_BYTES]{};
    music_path(path, stem, hooks);
    return music_open_stream(player, path, hooks);
}

int32_t
music_open_stream(MusicPlayer& player, const char* path, const PlaybackHooks& hooks) noexcept {
    if (player.startup_failed)
        return 0;
    if (player.stream)
        required(hooks.close, "close_stream")(hooks.context, player.stream);
    constexpr int32_t automatic_buffer = 0;
    player.stream =
        required(hooks.open, "open_stream")(hooks.context, player.driver, path, automatic_buffer);
    if (!player.stream)
        return 0;
    required(hooks.start, "start_stream")(hooks.context, player.stream);
    required(hooks.level, "stream_level")(hooks.context, player.stream, player.stream_volume);
    return 1;
}

int32_t music_set_mode(MusicPlayer& player, int32_t mode, const PlaybackHooks& hooks) noexcept {
    player.mode = mode;
    if (!mode)
        music_stop_stream(player, hooks);
    return 1;
}

int32_t music_stream_status(const MusicPlayer& player, const PlaybackHooks& hooks) noexcept {
    constexpr int32_t playing = 4;
    return player.stream &&
           required(hooks.status, "stream_status")(hooks.context, player.stream) == playing;
}

int32_t music_stop_stream(MusicPlayer& player, const PlaybackHooks& hooks) noexcept {
    music_close_stream(player, hooks);
    return 1;
}

void music_pump_stream(MusicPlayer& player, const PlaybackHooks& hooks) noexcept {
    constexpr int32_t held = 2;
    if (player.startup_failed || !player.count || player.music_state == held)
        return;
    if (!player.music_state) {
        music_stop_stream(player, hooks);
        return;
    }
    if (!player.mode) {
        player.music_state = 0;
        if (music_stream_status(player, hooks))
            music_stop_stream(player, hooks);
        return;
    }

    constexpr int32_t sequential = 1;
    if (player.mode == sequential && !music_stream_status(player, hooks)) {
        constexpr int32_t first = 1;
        player.current = player.current < first ? first : next_index(player.current);
        music_select_track(player, player.current, hooks);
        if (player.current > player.count)
            player.current = first;
    } else if (player.mode == playlist_mode && !music_stream_status(player, hooks)) {
        player.current = player.current < 0 ? 0 : next_index(player.current) % player.count;
        const auto index = player.current;
        if (index < 0 || index >= OA_KINGDOMS_MUSIC_TRACK_COUNT)
            not_implemented("music playlist index");
        if (player.numbered) {
            music_select_track(player, player.numbers[index], hooks);
        } else {
            const auto& name = player.names[index];
            if (std::find(std::begin(name), std::end(name), '\0') == std::end(name))
                not_implemented("unterminated music track name");
            music_open_stream(player, name, hooks);
        }
    }
    music_set_volume(player, player.stream_volume, hooks);
    player.music_state = armed;
    required(hooks.on_end, "stream_callback")(hooks.context, player.stream, stream_finished);
}

void music_set_volume(MusicPlayer& player, int32_t volume, const PlaybackHooks& hooks) noexcept {
    if (player.stream)
        required(hooks.level, "stream_level")(hooks.context, player.stream, volume);
    player.stream_volume = volume;
}

void music_shuffle_numbers(
    MusicPlayer& player, const uint8_t* numbers, uint32_t& random_state
) noexcept {
    if (!numbers) {
        player.count = 0;
        return;
    }
    uint8_t remaining[OA_KINGDOMS_MUSIC_TRACK_COUNT]{};
    int32_t count = 0;
    while (count < OA_KINGDOMS_MUSIC_TRACK_COUNT && numbers[count]) {
        remaining[count] = numbers[count];
        ++count;
    }
    player.count = count;
    for (int32_t i = 0; i < count; ++i) {
        const auto slot = draw_slot(count, random_state, [&](int32_t n) { return remaining[n]; });
        player.numbers[i] = remaining[slot];
        remaining[slot] = 0;
    }
    if (count == OA_KINGDOMS_MUSIC_TRACK_COUNT)
        player.names[0][0] = '\0';
    else
        player.numbers[count] = 0;
    player.numbered = 1;
}

int32_t
music_set_paused(const MusicPlayer& player, int32_t paused, const PlaybackHooks& hooks) noexcept {
    if (player.music_enabled && player.stream && player.music_state)
        required(hooks.pause, "pause_stream")(hooks.context, player.stream, paused);
    return 1;
}

void music_shuffle_track_list(
    MusicPlayer& player, const KingdomsGame& game, uint32_t& random_state
) noexcept {
    int32_t count = 0;
    for (const auto& name : game.music_track) {
        if (!name[0])
            break;
        ++count;
    }
    player.count = count;
    if (!count)
        return;

    decltype(KingdomsGame::music_track) remaining;
    std::memcpy(
        remaining, game.music_track, static_cast<size_t>(count) * OA_KINGDOMS_MUSIC_TRACK_BYTES
    );

    for (int32_t i = 0; i < count; ++i) {
        const auto slot =
            draw_slot(count, random_state, [&](int32_t n) { return remaining[n][0]; });
        auto& name = remaining[slot];
        const auto end = std::find(std::begin(name), std::end(name), '\0');
        if (end == std::end(name))
            not_implemented("unterminated music track name");
        *std::copy(name, end, player.names[i]) = '\0';
        name[0] = '\0';
    }

    if (count == OA_KINGDOMS_MUSIC_TRACK_COUNT) {
        constexpr uint32_t upper_bytes = 0xffffff00u;
        player.current = static_cast<int32_t>(static_cast<uint32_t>(player.current) & upper_bytes);
    } else {
        player.names[count][0] = '\0';
    }
    player.numbered = 0;
}

} // namespace oa::kingdoms::audio::music
