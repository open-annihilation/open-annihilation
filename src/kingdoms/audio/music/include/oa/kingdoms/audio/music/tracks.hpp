// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Music settings, menu track numbers and the match playlist.
#pragma once

#include "oa/kingdoms/audio/sound/world.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include <span>

namespace oa {
class AssetStore;
}

namespace oa::audio {
struct Mixer;
}

namespace oa::kingdoms::audio::music {

/// Music and wave playback share the match sound device.
using MusicPlayer = sound::WaveDevice;

/// Resolves resource names. Missing operations end the program when needed.
struct PathHooks {
    void* context{};
    /// Returns the active variant or null for the base directory.
    const char* (*variant)(void*){};
    /// Writes the terminated variant path or its base fallback to path.
    void (*build_path)(
        void*,
        const char* variant,
        std::span<char> path,
        const char* directory,
        const char* stem,
        const char* extension
    ){};
};

/// Supplies the menu definition from the archive.
struct InterfaceHooks : PathHooks {
    /// Opens the archived definition. Music supplies the description reader.
    data::tdf::reader::OpenPathHooks file{};
};

struct PlaybackHooks;
/// Takes the owner's current bindings and the stream that finished.
using StreamCallback = void (*)(const PlaybackHooks&, oa_ref32) noexcept;

/// Binds the console, file store and audio device. The owner resolves each
/// reference. Missing operations end the program when needed.
struct PlaybackHooks : PathHooks {
    /// Identifies the player to pump when a stream ends.
    oa_ref32 active{};
    /// Supplies the mounted music files for the directory count.
    const oa::AssetStore* files{};
    /// Resolves the match or active sound device to its live player.
    MusicPlayer& (*resolve)(void*, oa_ref32 player){};
    /// Reads the signed number at index in tokens, or fallback if absent.
    int32_t (*token_int)(void*, void* tokens, int32_t index, int32_t fallback){};
    /// Releases the open stream without changing the player's fields.
    void (*close)(void*, oa_ref32 stream){};
    /// Opens path on driver with the requested buffer size, zero for automatic.
    /// Returns the stream reference or zero on failure.
    oa_ref32 (*open)(void*, oa_ref32 driver, const char* path, int32_t buffer_size){};
    /// Starts the newly opened stream.
    void (*start)(void*, oa_ref32 stream){};
    /// Returns the full stream status word, four while playing.
    int32_t (*status)(void*, oa_ref32 stream){};
    /// Sets the open stream's level without changing the player's stored level.
    void (*level)(void*, oa_ref32 stream, int32_t volume){};
    /// Registers completion on the stream. A failed open passes zero.
    void (*on_end)(void*, oa_ref32 stream, StreamCallback callback){};
    /// Pauses the stream for a nonzero word and resumes it for zero.
    void (*pause)(void*, oa_ref32 stream, int32_t paused){};
};

/// Opens the numbered track requested by a console command.
///
/// @param game match holding the sound device
/// @param tokens console command and arguments
/// @param hooks console and playback operations
void music_open_track(const KingdomsGame& game, void* tokens, const PlaybackHooks& hooks) noexcept;

/// Reads the menu track numbers from the interface definition.
///
/// @param[in,out] tracks zero-terminated list, unchanged if the file or section is absent
/// @param hooks variant and archive operations
void music_load_interface_tracks(
    std::span<uint8_t, OA_KINGDOMS_MUSIC_TRACK_COUNT> tracks, const InterfaceHooks& hooks
) noexcept;

/// Pauses or resumes the stream if the match has a sound device.
///
/// @param game match holding the sound device
/// @param resume zero to pause, nonzero to resume
/// @param hooks playback operations
void music_pause_stream(
    const KingdomsGame& game, int32_t resume, const PlaybackHooks& hooks
) noexcept;

/// Starts enabled music when no stream is playing, applying both levels first.
///
/// @param game match holding the sound device
/// @param enabled music preference byte
/// @param music_volume stream level, 0 to 127
/// @param sound_volume wave level before scaling by 1024
/// @param[in,out] mixer output devices for the match
/// @param hooks playback operations
void music_start_track(
    const KingdomsGame& game,
    uint8_t enabled,
    int32_t music_volume,
    int32_t sound_volume,
    oa::audio::Mixer& mixer,
    const PlaybackHooks& hooks
) noexcept;

/// Prepares the player once and enables music even when the file count is zero.
///
/// @param[in,out] player sound device to prepare
/// @param self reference to player
/// @param[in,out] hooks file access and active player for stream callbacks
/// @return 1 if already loaded or newly prepared, 0 for a failed device
int32_t music_load_track(MusicPlayer& player, oa_ref32 self, PlaybackHooks& hooks) noexcept;

/// Closes a live stream and clears playback. An absent stream changes nothing.
///
/// @param[in,out] player sound device
/// @param hooks stream operations
void music_close_stream(MusicPlayer& player, const PlaybackHooks& hooks) noexcept;

/// Stores the enable word and arms playback or stops and disarms it.
///
/// @param[in,out] player sound device
/// @param enabled zero to disable
/// @param hooks stream operations
void music_set_enabled(MusicPlayer& player, int32_t enabled, const PlaybackHooks& hooks) noexcept;

/// Counts matching wave files in the active music directory.
///
/// @param[in,out] player receives the file count
/// @param hooks variant and file access
/// @return stored count
int32_t music_query_player(MusicPlayer& player, const PlaybackHooks& hooks) noexcept;

/// Builds a numbered track path and starts it.
///
/// @param[in,out] player sound device
/// @param number signed track number
/// @param hooks variant and stream operations
/// @return one on success, zero on failure
int32_t
music_select_track(MusicPlayer& player, int32_t number, const PlaybackHooks& hooks) noexcept;

/// Replaces the stream, starts it and applies the stored level.
///
/// @param[in,out] player sound device
/// @param path terminated file name
/// @param hooks stream operations
/// @return one if started, zero for device or open failure
/// @quirk Replacing a stream keeps playback armed even if the new open fails.
int32_t
music_open_stream(MusicPlayer& player, const char* path, const PlaybackHooks& hooks) noexcept;

/// Stores the play mode and stops the stream for mode zero.
///
/// @param[in,out] player sound device
/// @param mode zero for off, one for sequential numbers, two for a playlist
/// @param hooks stream operations
/// @return one
int32_t music_set_mode(MusicPlayer& player, int32_t mode, const PlaybackHooks& hooks) noexcept;

/// Tests whether the current stream is playing.
///
/// @param player sound device
/// @param hooks stream operations
/// @return one for a playing stream, zero otherwise
int32_t music_stream_status(const MusicPlayer& player, const PlaybackHooks& hooks) noexcept;

/// Stops music by closing its stream.
///
/// @param[in,out] player sound device
/// @param hooks stream operations
/// @return one even when already closed
int32_t music_stop_stream(MusicPlayer& player, const PlaybackHooks& hooks) noexcept;

/// Advances idle music, applies the level and registers completion, or stops.
///
/// @param[in,out] player sound device and playlist
/// @param hooks variant and stream operations
/// @quirk Sequential play opens the next number before wrapping the index.
void music_pump_stream(MusicPlayer& player, const PlaybackHooks& hooks) noexcept;

/// Sets the live level and remembers it for future tracks.
///
/// @param[in,out] player sound device
/// @param volume stream level
/// @param hooks stream operations
void music_set_volume(MusicPlayer& player, int32_t volume, const PlaybackHooks& hooks) noexcept;

/// Shuffles byte numbers, drawing again for spent slots.
///
/// @param[in,out] player destination playlist
/// @param numbers zero-terminated numbers or 32 occupied slots, null to clear only the count
/// @param[in,out] random_state state of the game's 15-bit random sequence
/// @quirk A full list writes its terminator at the start of the first name.
void music_shuffle_numbers(
    MusicPlayer& player, const uint8_t* numbers, uint32_t& random_state
) noexcept;

/// Pauses or resumes only an enabled, open stream with playback armed.
///
/// @param player sound device
/// @param paused zero to resume
/// @param hooks stream operations
/// @return one even when no request reaches the device
int32_t
music_set_paused(const MusicPlayer& player, int32_t paused, const PlaybackHooks& hooks) noexcept;

/// Shuffles consecutive nonempty track names, drawing again for a used slot.
///
/// @param[in,out] player destination playlist
/// @param game match holding the file names
/// @param[in,out] random_state state of the game's 15-bit random sequence
/// @quirk An empty list changes only the count. A full list clears the low
/// byte of the current index when it terminates the names.
void music_shuffle_track_list(
    MusicPlayer& player, const KingdomsGame& game, uint32_t& random_state
) noexcept;

} // namespace oa::kingdoms::audio::music
