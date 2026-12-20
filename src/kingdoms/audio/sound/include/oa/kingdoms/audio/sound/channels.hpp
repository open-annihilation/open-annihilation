// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match sounds, timed alerts and the interface sound channels.
#pragma once

#include "oa/audio/game_audio.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_sounds.hpp"

#include <array>
#include <iosfwd>
#include <span>
#include <string>

namespace oa::kingdoms::audio::sound {

/// Device and match services. A missing service ends the program when needed.
struct SoundHooks {
    /// Passed back to each service. May be null for stateless services.
    void* context{};
    /// Releases one match sample, including a zero handle. Required for each filled slot.
    void (*free_sample)(void*, oa_ref32 sample){};
    /// Stops all voices on the match device. Required when the device has not failed.
    void (*stop)(void*, oa_ref32 device){};
    /// Resolves a unit definition reference. Required once the alert is due.
    const KingdomsUnitDef& (*definition)(void*, oa_ref32 def){};
    /// Resolves the definition's side reference. Required once the alert is due.
    const KingdomsSide& (*side)(void*, oa_ref32 side){};
    /// Plays a key, registering it on a miss. Required for a due, nonempty alert.
    void (*named)(void*, const char* key, int32_t priority, uint8_t repeat, int32_t volume){};
    /// Registers a file with no key. Required for deferred sounds. Returns the full slot index.
    uint32_t (*register_file)(void*, const char* file){};
    /// Plays a match slot. Required for a chosen sound. Returns zero if it did not start.
    int32_t (*world)(void*, uint32_t index, int32_t priority, uint8_t repeat, int32_t volume){};
    /// Loads the complete path on the channel loader. Required on a miss with a loader.
    /// Returns the whole sample handle, zero on failure.
    int32_t (*load)(void*, oa_ref32 loader, const char* path){};
    /// Releases the sample on its loader. Required on the last release with a loader.
    void (*unload)(void*, oa_ref32 loader, int32_t sample){};
    /// Starts the sample on its loader. Required for a live channel with a loader.
    /// Returns zero if the sample did not start.
    int32_t (*play)(
        void*,
        oa_ref32 loader,
        int32_t sample,
        int32_t level,
        int32_t priority,
        int32_t pan,
        uint8_t repeat
    ){};
};

/// Releases the match's sound handles in increasing slot order.
/// @param[in,out] game match whose count is cleared after the last release
/// @param hooks match sample release
void audio_free_sound_handles(KingdomsGame& game, const SoundHooks& hooks);

/// Stops all samples unless the sound device has failed.
/// @param game match owning the device
/// @param state device failure mark
/// @param hooks device stop service
void audio_stop_all_samples(
    const KingdomsGame& game, const PlaybackState& state, const SoundHooks& hooks
);

/// Stores the first case-insensitive match for a sound category.
/// @param table sound classes in definition order
/// @param name category name or null to clear the selection
/// @param[out] category selected index or -1 when absent
void audio_store_sound_category(
    const data::defs_sounds::SoundClassTable& table, const char* name, int32_t& category
);

/// Plays the side's under-attack sound when its deadline is reached.
/// @param unit unit whose definition selects the side
/// @param seconds current high-resolution clock in seconds
/// @param[in,out] deadline next eligible millisecond, unchanged for an empty name
/// @param hooks definition and side lookup and named playback
/// @quirk Whole milliseconds are taken before adding the side's fractional delay.
void audio_play_unit_sound(
    const KingdomsUnit& unit, double seconds, int32_t& deadline, const SoundHooks& hooks
);

/// Plays the monarch alarm when due and schedules it fifteen seconds ahead.
/// @param seconds current high-resolution clock in seconds
/// @param[in,out] deadline next eligible millisecond
/// @param hooks named playback
void audio_alarm_monitor(double seconds, int32_t& deadline, const SoundHooks& hooks);

/// Draws a weighted sound and registers a deferred file on its first use.
/// @param[in,out] table classes with owned file names and cached slot indices
/// @param category selected class index or -1 for none
/// @param event case-sensitive event name, null or missing selects the first pool
/// @param priority playback priority
/// @param volume playback level from 0 to 127
/// @param[in,out] random_state state of the match's runtime random stream
/// @param[out] weights scratch space for one weight per choice in the selected pool
/// @param hooks file registration and world playback
void audio_play_weighted_category_sound(
    data::defs_sounds::SoundClassTable& table,
    int32_t category,
    const char* event,
    int32_t priority,
    int32_t volume,
    uint32_t& random_state,
    std::span<float> weights,
    const SoundHooks& hooks
);

/// Playback level, priority, pan and repeat flag for interface sound channels.
inline constexpr oa::audio::game_audio::ChannelPlayParams channel_play_params{85, 4, 64, play_once};

/// Owns the strings referenced by one interface sound handler. Slot zero is
/// null. Each handler needs one prefix and one name for each of its channels.
struct SoundHandler {
    KingdomsSoundHandler& record;
    const SoundHooks& hooks;
    std::array<std::string, OA_KINGDOMS_SOUND_CHANNELS + 2> names{};

    /// Creates empty strings for the prefix and every channel, without a loader.
    /// @param calls interface dispatch table reference
    /// @return the initialized record
    KingdomsSoundHandler& construct(oa_ref32 calls);

    /// Releases occupied samples in slot order and drops the handler's strings.
    /// @param base_calls dispatch table reference after the sound handler closes
    void destroy(oa_ref32 base_calls);

    /// Retains a matching name or claims the first free channel.
    /// @param name bare sample name, compared without regard to ASCII case
    /// @return channel index or -1 if full
    /// @quirk Even an unused channel can match an empty name.
    [[nodiscard]] int32_t find_or_claim_channel(const char* name);

    /// Drops one use and clears the name and sample on the last release.
    /// @param slot channel index, ignored when out of range or unused
    void release_channel(int32_t slot);

    /// Adds a use to an occupied channel.
    /// @param slot channel index, ignored when out of range or unused
    void retain(int32_t slot);

    /// Reads a length-prefixed sound name and claims it when nonempty.
    /// @param[in,out] input interface stream positioned at the version
    /// @return channel index or -1 for an empty name, a full table or invalid input
    [[nodiscard]] int32_t load_from_stream(std::istream& input);

    /// Writes a version, a byte length and an optional sound name, then flushes.
    /// @param[in,out] output interface stream
    /// @param slot channel index, saved as empty when out of range or unused
    void write(std::ostream& output, int32_t slot) const;

    /// Plays a live channel once through its loader.
    /// @param slot channel index, ignored when out of range or unused
    void play(int32_t slot) const;
};

} // namespace oa::kingdoms::audio::sound
