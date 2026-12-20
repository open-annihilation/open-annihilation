// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match sounds, unit script requests and wave output state.
#pragma once

#include "oa/audio/mixer.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/core/unit.hpp"

namespace oa::kingdoms::audio::sound {

#pragma pack(push, 1)

/// A playing copy and the sample it belongs to.
struct WaveVoice {
    oa_ref32 copy{};
    oa_ref32 sample{};
    uint32_t repeating{};
    int32_t priority{};
    uint32_t stamp{};
};

/// The match device has room for 32 simultaneous voices, including repeats.
struct WaveDevice {
    int32_t started{};
    int32_t output_count{};
    uint32_t saved_volume{};
    oa_ref32 window{};
    int32_t voice_limit{};
    int32_t voice_count{};
    uint32_t voice_serial{};
    int32_t rate{};
    int32_t bits{};
    int32_t channels{};
    WaveVoice voices[oa::audio::voice_slots]{};
    oa_ref32 driver{};
    int32_t startup_failed{};
    int32_t initial_selection{}; ///< ? set to -1 before music starts
    int32_t music_started{};
    int32_t count{};
    int32_t numbered{}; ///< nonzero selects numbers instead of file names
    uint8_t numbers[OA_KINGDOMS_MUSIC_TRACK_COUNT]{};
    decltype(KingdomsGame::music_track) names{};
    int32_t current{};
    int32_t mode{};
    oa_ref32 stream{};
    int32_t stream_volume{};
    int32_t music_enabled{};
    int32_t music_state{};
    uint32_t music_tail{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(WaveVoice, 0x14);
OA_ASSERT_OFFSET(WaveVoice, copy, 0);
OA_ASSERT_OFFSET(WaveVoice, sample, 4);
OA_ASSERT_OFFSET(WaveVoice, repeating, 8);
OA_ASSERT_OFFSET(WaveVoice, priority, 0xc);
OA_ASSERT_OFFSET(WaveVoice, stamp, 0x10);
OA_ASSERT_SIZE(WaveDevice, 0x237c);
OA_ASSERT_OFFSET(WaveDevice, started, 0);
OA_ASSERT_OFFSET(WaveDevice, output_count, 4);
OA_ASSERT_OFFSET(WaveDevice, saved_volume, 8);
OA_ASSERT_OFFSET(WaveDevice, window, 0xc);
OA_ASSERT_OFFSET(WaveDevice, voice_limit, 0x10);
OA_ASSERT_OFFSET(WaveDevice, voice_count, 0x14);
OA_ASSERT_OFFSET(WaveDevice, voice_serial, 0x18);
OA_ASSERT_OFFSET(WaveDevice, rate, 0x1c);
OA_ASSERT_OFFSET(WaveDevice, bits, 0x20);
OA_ASSERT_OFFSET(WaveDevice, channels, 0x24);
OA_ASSERT_OFFSET(WaveDevice, voices, 0x28);
OA_ASSERT_OFFSET(WaveDevice, driver, 0x2a8);
OA_ASSERT_OFFSET(WaveDevice, startup_failed, 0x2ac);
OA_ASSERT_OFFSET(WaveDevice, initial_selection, 0x2b0);
OA_ASSERT_OFFSET(WaveDevice, music_started, 0x2b4);
OA_ASSERT_OFFSET(WaveDevice, count, 0x2b8);
OA_ASSERT_OFFSET(WaveDevice, numbered, 0x2bc);
OA_ASSERT_OFFSET(WaveDevice, numbers, 0x2c0);
OA_ASSERT_OFFSET(WaveDevice, names, 0x2e0);
OA_ASSERT_OFFSET(WaveDevice, current, 0x2360);
OA_ASSERT_OFFSET(WaveDevice, mode, 0x2364);
OA_ASSERT_OFFSET(WaveDevice, stream, 0x2368);
OA_ASSERT_OFFSET(WaveDevice, stream_volume, 0x236c);
OA_ASSERT_OFFSET(WaveDevice, music_enabled, 0x2370);
OA_ASSERT_OFFSET(WaveDevice, music_state, 0x2374);
OA_ASSERT_OFFSET(WaveDevice, music_tail, 0x2378);

/// Voice limits and slot priority rules for the Kingdoms wave device.
inline constexpr oa::audio::VoiceRules wave_device_voice_rules{
    oa::audio::default_voice_limit, 0, true, oa::audio::default_voice_limit, 4
};

/// Sight query made before a unit plays a sound.
struct UnitSoundHooks {
    void* context{};
    /// Returns 1 for the player's own unit or a visible footprint, 0 otherwise.
    /// Reads both records without changing them. Null ends the program when queried.
    int32_t (*unit_in_sight)(
        void* context, const KingdomsPlayer& player, const KingdomsUnit& unit
    ){};
};

/// Counts the voices available to unit scripts and ambient map sounds.
///
/// @param mixer match voice limit and current use
/// @return remaining voices, floored at zero
[[nodiscard]] int32_t audio_available_voices(const oa::audio::Mixer& mixer) noexcept;

/// Counts wave outputs and saves the first readable volume, or all ones.
///
/// @param[in,out] device receives the count and saved volume
/// @param[in,out] mixer receives both values and supplies the required output queries
void audio_wave_out_device_count(WaveDevice& device, oa::audio::Mixer& mixer);

/// Prepares a fresh wave device and its mixer before opening the driver.
///
/// @param[in,out] device retains the window, format and track data
/// @param[in,out] mixer fresh mixer with its output queries installed
/// @return the address of device
WaveDevice* audio_init_wave_device(WaveDevice& device, oa::audio::Mixer& mixer);

/// Releases a sample and stops its voices unless device startup failed.
///
/// @param device match device that owns the sample
/// @param[in,out] mixer shared mixer holding the sample buffers
/// @param sample sample handle, or zero for none
void audio_free_sample_record(
    const WaveDevice& device, oa::audio::Mixer& mixer, oa::audio::SampleId sample
);

/// Plays a sound from the match table at centre pan.
///
/// @param playback match, sound gates and device calls
/// @param index slot in the sound table or missing_sound_index
/// @param priority voice priority
/// @param repeat low byte passed to the device, zero for one play
/// @param volume playback level from 0 to 127
/// @return the device result, or zero for a missing sound or closed gate
[[nodiscard]] int32_t audio_play_world_sound(
    const SoundPlayback& playback, int32_t index, int32_t priority, uint32_t repeat, int32_t volume
);

/// Looks up a sound key, registering the file on a miss, then plays it at centre pan.
///
/// @param playback match, sound gates, registry and device calls
/// @param name non-null sound key
/// @param priority voice priority
/// @param repeat low byte passed to the device, zero for one play
/// @param volume playback level from 0 to 127
/// @return the result of audio_play_world_sound
/// @quirk A full registry returns slot zero, which is still played.
[[nodiscard]] int32_t audio_play_named_sound(
    const SoundPlayback& playback,
    const char* name,
    int32_t priority,
    uint32_t repeat,
    int32_t volume
);

/// Plays a unit script sound at the unit's position or, for priority 7, at centre pan.
///
/// Priorities 0 and 1 require a visible unit on screen and a free voice.
/// Priorities 2 through 6 require only unit sight before positional playback.
///
/// @param playback match and view used to place the sound
/// @param unit script's resolved unit, unused for priority 7
/// @param name non-null sound key
/// @param flags low three bits select priority, bit 5 repeats a priority 7 sound
/// @param visible on-screen slot identifiers named by the match's hot_ids
/// @param mixer match mixer whose free voices are counted
/// @param hooks unit sight query for the periodic seat
/// @return zero whether or not the sound plays
[[nodiscard]] int32_t audio_play_positional_sound(
    const SoundPlayback& playback,
    const KingdomsUnit* unit,
    const char* name,
    uint32_t flags,
    std::span<const uint16_t> visible,
    const oa::audio::Mixer& mixer,
    const UnitSoundHooks& hooks
);

} // namespace oa::kingdoms::audio::sound
