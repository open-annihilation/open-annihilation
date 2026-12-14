// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device format, startup wave, view level, and playback of one placed sound.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <stdint.h>

#include <span>
#include <string_view>

namespace oa::kingdoms::audio::sound {

/// Sample rate, in hertz, passed when the device opens.
inline constexpr uint32_t device_sample_rate = 22050;

/// Bits per sample passed when the device opens.
inline constexpr uint16_t device_bits = 16;

/// Channel count passed when the device opens.
inline constexpr uint16_t device_channels = 2;

/// Wave played once after the device opens, then stopped.
inline constexpr std::string_view startup_wave = "sounds\\menubutton.wav";

/// How long that wave is left playing, in milliseconds.
inline constexpr uint32_t startup_pause_ms = 200;

/// Volume of the startup wave.
inline constexpr int32_t startup_volume = 0;

/// Priority of the startup wave.
inline constexpr int32_t startup_priority = 0;

/// Pan of the startup wave.
inline constexpr int32_t startup_pan = 0;

/// Flag passed with the startup wave.
inline constexpr uint8_t startup_flag = 0;

/// Volume used when the sound's position is inside the view.
inline constexpr int32_t volume_in_view = 127;

/// Volume used when the sound's position is outside the view.
inline constexpr int32_t volume_outside_view = 64;

/// Lowest pan passed with those volumes.
inline constexpr int32_t pan_min = 0;

/// Highest pan passed with those volumes.
inline constexpr int32_t pan_max = 127;

/// Sound index that means the name is not in the table.
inline constexpr int32_t missing_sound_index = 0xffff;

/// Map units in each cell of the view.
inline constexpr uint32_t units_per_cell = 16;

/// Whole map cells the fixed-point position shifts down by, toward zero.
inline constexpr int32_t cell_shift = 20;

/// Added to a negative fixed-point position before that shift.
inline constexpr uint32_t cell_bias = 0xfffff;

/// Converts a world position to a whole map cell.
///
/// @param fixed coordinate in 16.16 map units
/// @return cell coordinate rounded toward zero
constexpr int32_t whole_cell(int32_t fixed) noexcept {
    const uint32_t bias = static_cast<uint32_t>(fixed >> 31) & cell_bias;
    const uint32_t sum = static_cast<uint32_t>(fixed) + bias;
    return static_cast<int32_t>(sum) >> cell_shift;
}

/// Flag passed when a placed sound plays once.
inline constexpr uint8_t play_once = 0;

/// Volume and pan for one sound at whole map coordinates.
struct PlacedLevel {
    int32_t volume{};
    int32_t pan{};
};

/// Volume and pan of a sound against the view.
///
/// The sound is inside when view_x <= x <= view_x + 16 * width and
/// view_y <= z <= view_y + 16 * height. Inside uses volume_in_view and
/// outside uses volume_outside_view. Pan is
/// ((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64, then clamped
/// to pan_min..pan_max. Products, sums and differences wrap at 32 bits.
/// Comparisons are signed. Both signed divisions round toward zero, with
/// width halved before scaling. The wrapped 16 * width must be nonzero.
///
/// @param x map x of the sound
/// @param z map z of the sound
/// @param view_x left of the view
/// @param view_y top of the view
/// @param width view width in cells
/// @param height view height in cells
/// @return the volume and the pan
constexpr PlacedLevel placed_level(
    int32_t x, int32_t z, int32_t view_x, int32_t view_y, int32_t width, int32_t height
) noexcept {
    const uint32_t span_x = static_cast<uint32_t>(width) * units_per_cell;
    const uint32_t span_z = static_cast<uint32_t>(height) * units_per_cell;
    const uint32_t left = static_cast<uint32_t>(view_x);
    const int32_t right = static_cast<int32_t>(left + span_x);
    const int32_t bottom = static_cast<int32_t>(static_cast<uint32_t>(view_y) + span_z);
    const bool inside = view_x <= x && x <= right && view_y <= z && z <= bottom;

    constexpr uint32_t pan_center = 64;
    const uint32_t half_width = static_cast<uint32_t>(width / 2) * units_per_cell;
    const uint32_t offset = static_cast<uint32_t>(x) - half_width - left;
    const int32_t numerator = static_cast<int32_t>(offset * pan_center);
    const int32_t shift = numerator / static_cast<int32_t>(span_x);
    int32_t pan = static_cast<int32_t>(static_cast<uint32_t>(shift) + pan_center);
    if (pan < pan_min)
        pan = pan_min;
    else if (pan > pan_max)
        pan = pan_max;
    return PlacedLevel{inside ? volume_in_view : volume_outside_view, pan};
}

/// Whether playback may start. Both fields must be nonzero.
struct SoundGate {
    /// Nonzero while sounds may play.
    int32_t armed{};
    /// Nonzero while sounds may play.
    uint8_t mark{};
};

/// One sound's world position. Each coordinate is a 16.16 map word.
struct SoundPlace {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// View size in map cells.
///
/// The match record carries these two counts in block_after_map_tiles_y and
/// has not named them. The caller passes the counts.
struct ViewCells {
    int32_t width{};
    int32_t height{};
};

/// Whether the device failed to open. A later placed sound plays nothing.
struct PlaybackState {
    uint8_t sound_failed{};
};

/// Calls playback makes into the device, the text table, the sound table and the mixer.
///
/// An unset call ends the program and names the call. It does not skip.
/// context is handed back to every call except the handler load, whose
/// receiver is the handler.
struct PlaybackHooks {
    void* context{};

    /// Opens the device at rate, bits and channels for the window.
    ///
    /// Stores the window before it looks at whether the device is already open.
    /// Returns 0 when the device is already open, without playing the startup
    /// wave, and when the open fails. Returns nonzero when the device was
    /// opened. On that success the startup wave has been played at
    /// startup_volume, startup_priority, startup_pan and startup_flag, left
    /// for startup_pause_ms, then stopped.
    int32_t (*open_device)(
        void* context, uint32_t rate, uint16_t bits, uint16_t channels, uint32_t window
    ){};

    /// Starts music after the device opens.
    void (*start_music)(void* context){};

    /// Returns the text stored for key. The text is not null.
    const char* (*lookup_text)(void* context, const char* key){};

    /// Returns the device's last failure text. The text is not null.
    const char* (*device_error)(void* context){};

    /// Shows a notice with one body paragraph.
    void (*show_notice)(void* context, const char* title, const char* text){};

    /// Returns the first matching sound index or 0xffff. Bind to the shared
    /// lookup over the match's sound_key rows and signed sound_count. Each row starts
    /// 32 bytes after the last. Skip rows starting with zero and fold A to Z
    /// to lower case. Compare to the terminating zero, even across rows.
    /// An unset lookup ends the program.
    int32_t (*find_sound)(void* context, const char* name){};

    /// Plays one sample at volume and pan, both 0..127, with priority and flag.
    ///
    /// A sample of 0 plays nothing and returns 0. flag 0 plays once. Any other
    /// flag repeats until the voice is stopped. Returns 0 when the sound does
    /// not start, and nonzero when it does.
    int32_t (*play_sample)(
        void* context, uint32_t sample, int32_t volume, int32_t priority, int32_t pan, uint8_t flag
    ){};

    /// Resolves a name that is not in the key table.
    ///
    /// Searches the stored file names. When the name is new and another slot
    /// fits, stores it and returns that slot. When the table cannot take
    /// another slot, returns 0. The returned index is what is then played.
    int32_t (*register_sound)(void* context, const char* name){};

    /// Loads the named wave. The first argument is the handler, which receives
    /// the load, not hooks.context. Returns the load's result.
    int32_t (*load_wave)(void* handler, const char* name){};
};

/// The match's view of sound playback, which the positional play reads.
struct SoundPlayback {
    const KingdomsGame& game;
    const KingdomsMatchSettings& settings;
    const SoundGate& gate;
    const PlaybackState& state;
    ViewCells view;
    std::span<const sim::map::MapPlot> plots{};
    /// Word grid used when `settings.los_on` is 0.
    const uint16_t* sight{};
    /// Byte map used when `settings.los_on` is not 0.
    const uint8_t* los{};
    const PlaybackHooks& hooks;
};

/// Names the routines of this unit that have no body yet.
///
/// @return pending calls in the shared sound registry and mixer
[[nodiscard]] std::span<const std::string_view> not_implemented_playback() noexcept;

/// Opens the sound device, and shows a notice when that fails.
///
/// The device is asked for device_sample_rate, device_bits and device_channels,
/// with the match window. When the open returns nonzero, music is started and
/// state is left as it was. When the open returns 0, sound_failed is set, and
/// a notice is shown whose title is the text for GENERIC_ERROR_TITLE and whose
/// body is the text for SOUND_INIT_ERROR_MESSAGE followed by the device error.
///
/// @param game match whose window is passed to the device
/// @param[in,out] state sound_failed is set when the device does not open
/// @param hooks device, text and notice calls
void audio_report_init_failure(
    const KingdomsGame& game, PlaybackState& state, const PlaybackHooks& hooks
);

/// Plays the sound at index at a world position, or returns 0 when it does not.
///
/// Returns 0 for missing_sound_index, a closed gate, a failed device, an
/// off-map cell or a cell the periodic seat cannot see. Otherwise the sample
/// in sound_handle[index] plays once at the given priority with volume and
/// pan from placed_level.
///
/// When playback reaches the sound table, an index outside 0..1023 ends the
/// program. A periodic seat past the player records also ends the program.
/// After the sight test, a view width whose product with 16 is zero in
/// 32 bits ends the program before the pan calculation.
///
/// The high half of each 16.16 word is the world short. The column is that x
/// short shifted down by 5. The row is the z short minus half the y short,
/// shifted the same way. sight is the word grid used when settings.los_on is 0.
/// los is the seat's byte map used otherwise. The caller passes the grids the
/// match's sight_grid and the seat's los_bytes name.
///
/// @param game match; periodic_seat selects the seat, and view_x and view_y the view
/// @param settings los_on selects the byte map
/// @param gate both fields nonzero or the sound is not played
/// @param state a set sound_failed plays nothing
/// @param place world position, 16.16
/// @param index sound-table index, or missing_sound_index
/// @param priority passed on to the play call
/// @param view view size in cells
/// @param plots map plots in row order
/// @param sight word grid for the periodic seat's bit; required when los_on is 0
/// @param los byte map for the seat; required when los_on is not 0
/// @param hooks sample playback
/// @return the play call's return, or 0 when the sound is not played
[[nodiscard]] int32_t audio_play_positional(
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
);

/// Plays the sound named name at a world position.
///
/// Asks find_sound for the index. A miss asks register_sound for the index,
/// and that index is played, including 0. The position, gates and return
/// follow audio_play_positional.
///
/// @param game match whose sound_key and sound_count are searched
/// @param settings los_on selects the byte map
/// @param gate both fields nonzero or the sound is not played
/// @param state a set sound_failed plays nothing
/// @param place world position, 16.16
/// @param name sound key; a null name ends the program
/// @param priority passed on to the play call
/// @param view view size in cells
/// @param plots map plots in row order
/// @param sight word grid used when los_on is 0
/// @param los byte map used when los_on is not 0
/// @param hooks sound lookup, registration and sample playback
/// @return the play call's return, or 0 when the sound is not played
[[nodiscard]] int32_t play_named_at(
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
);

/// Loads a wave through the sound handler.
///
/// Returns -1 when handler is null. Otherwise calls the handler load with
/// the handler as its receiver and returns that result.
///
/// @param handler sound handler; null when none is installed, and the load's receiver
/// @param name wave name passed to the handler
/// @param hooks handler load; required when handler is not null
/// @return -1 when there is no handler, otherwise the load's return
[[nodiscard]] int32_t
load_handler_wave(void* handler, const char* name, const PlaybackHooks& hooks);

} // namespace oa::kingdoms::audio::sound
