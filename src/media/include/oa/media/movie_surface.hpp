// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Movie playback that does not know which game's frame it draws into.
// The caller supplies the playback record, the frame, the decoder and the
// choices that differ from one game to the other.

#include <cstdint>

namespace oa::media::playback {

/// How many stop keys a policy can name.
inline constexpr int32_t max_stop_keys = 4;

/// Decoder colour-remap flags of a display pixel format (0 = 8-bit).
enum MovieFormat : uint32_t {
    movie_format_8bit = 0,
    movie_format_rgb555 = 0x80000000u,
    movie_format_bgr565 = 0xA0000000u, // 0xF800/0x07C0/0x003F masks
    movie_format_rgb565 = 0xC0000000u,
    movie_format_rgb655 = 0xE0000000u, // 0xFC00/0x03E0/0x001F masks
};

/// One input event the playback loop understands.
enum class MovieEvent : uint8_t {
    none,       ///< nothing waiting
    other,      ///< an event the caller has not named as a stop key
    key_char,   ///< a character key
    quit_key,   ///< a quit key
    system_key, ///< a system key, for a caller that tells it from a character
};

/// Opens, paces and decodes one movie. The caller fills the pointers it uses.
struct MovieDecoder {
    void* user{};
    /// Opens a movie with the caller's flags. Returns non-zero on success.
    int32_t (*open)(void* user, const char* path, uint32_t flags){};
    /// Closes the movie. Null skips the call.
    void (*close)(void* user){};
    /// Enables or disables the movie's sound track. Null skips the call.
    void (*set_sound)(void* user, int32_t enabled){};
    /// Non-zero while the next frame is not due yet. Null means the frame is due.
    int32_t (*wait)(void* user){};
    /// Decodes the current frame at a pixel origin. `pitch` is the row stride in bytes.
    void (*decode_frame)(void* user, uint8_t* pixels, int32_t pitch, int32_t x, int32_t y){};
    /// Advances to the next frame. Null leaves the frame number where it is.
    void (*next_frame)(void* user){};
    /// Current frame's palette as RGB triples, or null when unchanged.
    const uint8_t* (*frame_palette)(void* user){};
    /// Non-zero when the last decode refreshed the whole frame.
    int32_t (*full_frame_updated)(void* user){};
    /// Frame number the movie is at. Null is read as 0.
    int32_t (*frame_index)(void* user){};
    /// Frame count. Null is read as 0.
    int32_t (*frame_count)(void* user){};
    /// Frame width in pixels. Null is read as 0.
    int32_t (*width)(void* user){};
    /// Frame height in rows. Null is read as 0.
    int32_t (*height)(void* user){};
};

/// The window's input. A null pointer skips that call.
struct MovieInput {
    void* user{};
    /// Returns the next pending event, or none.
    MovieEvent (*poll)(void* user){};
    /// Non-zero while the window has input focus. Null means it has focus.
    int32_t (*focused)(void* user){};
    /// Requests that the game leave.
    void (*request_quit)(void* user){};
};

/// When the play loop stops asking for another frame.
enum class PlaybackEnd : uint8_t {
    /// Draw while the stopped word is clear. The frame routine sets it.
    until_stopped,
    /// Stop when the frame number equals the frame count, before that frame is drawn.
    until_number_reaches_count,
};

/// One event that ends playback, and what the loop reports for it.
struct StopKey {
    MovieEvent event{MovieEvent::none};
    int32_t result{};      ///< value play_movie returns for this event
    int32_t quits{};       ///< non-zero: ask the input to leave the game
    int32_t returns_now{}; ///< non-zero: return result at once
    int32_t set_stopped{}; ///< non-zero: set the playback record's stopped word
    /// Non-zero: run the policy's screen clear first. When no pass has yet
    /// found nothing waiting, then wait for the frame and draw it.
    int32_t clears_screen{};
};

/// The choices a caller makes. Nothing here is a particular game's value
/// unless that caller stored it.
struct MoviePolicy {
    PlaybackEnd end{PlaybackEnd::until_stopped};
    /// The drawn frame is the last when its number plus this equals the frame count.
    int32_t last_index_offset{};
    /// Canvas width in pixels. Zero leaves the horizontal origin at 0.
    int32_t canvas_width{};
    /// Canvas height in rows. Zero leaves the vertical origin at 0.
    int32_t canvas_height{};
    /// Flags passed to the decoder's open.
    uint32_t open_flags{};
    /// Non-zero: hand the frame's RGB palette to the presenter.
    int32_t copy_palette{};
    /// Non-zero: skip a frame while the window lacks focus.
    int32_t check_focus{};
    StopKey stop_keys[max_stop_keys]{};
    /// How many entries of stop_keys are used, at most max_stop_keys.
    int32_t stop_key_count{};
    /// Called when a frame is not due yet. Null polls again.
    void (*when_not_due)(void* user){};
    void* when_not_due_user{};
    /// Value play_movie returns when playback reaches the policy's end and
    /// no stop key gave a result of its own.
    int32_t end_result{};
    /// Clears the screen for a stop key that asks for it. Null skips the clear.
    void (*clear_screen)(void* user){};
    void* clear_screen_user{};
};

/// One movie's playback, for a caller that keeps no palette of its own.
///
/// A caller may use any record that has these four members. Their offsets
/// and the record's size are the caller's.
struct MoviePlayback {
    MovieDecoder decoder{};
    int32_t last_full_frame{}; ///< one past the last full-frame update
    int32_t stopped{};         ///< non-zero once playback should end
    uint32_t format{};         ///< a MovieFormat value the caller stored
    int32_t owns_device{};     ///< cleared by open and close; never read
};

/// Opens a movie and sets its sound on or off.
///
/// Clears the stopped word and the full-frame counter first. Runs `simulate`
/// once when it is set and `simulate_rate` is not 0, then asks the decoder
/// to open `path` with `open_flags`.
///
/// @tparam Playback record with decoder, stopped, last_full_frame and owns_device
/// @param[in,out] movie playback record whose decoder opens the file
/// @param path movie file path
/// @param sound non-zero to play the movie's sound track
/// @param simulate_rate rate passed to `simulate`; 0 skips the call
/// @param simulate pacing hook run once before opening; null skips the call
/// @param open_flags flags passed to the decoder's open
/// @return 1 when the movie opened, 0 when it cannot be opened
template <class Playback>
int32_t open_movie(
    Playback& movie,
    const char* path,
    int32_t sound,
    int32_t simulate_rate,
    int32_t (*simulate)(int32_t rate),
    uint32_t open_flags
) noexcept {
    movie.stopped = 0;
    movie.last_full_frame = 0;
    if (simulate != nullptr && simulate_rate != 0) {
        simulate(simulate_rate);
    }
    if (movie.decoder.open == nullptr ||
        movie.decoder.open(movie.decoder.user, path, open_flags) == 0) {
        return 0;
    }
    if (movie.decoder.set_sound != nullptr) {
        movie.decoder.set_sound(movie.decoder.user, sound != 0 ? 1 : 0);
    }
    movie.owns_device = 0;
    return 1;
}

/// Closes the movie.
///
/// @tparam Playback record with decoder and owns_device
/// @param[in,out] movie playback record whose decoder closes
template <class Playback>
void close_movie(Playback& movie) noexcept {
    if (movie.decoder.close != nullptr) {
        movie.decoder.close(movie.decoder.user);
    }
    movie.owns_device = 0;
}

/// Maps a display pixel format to the decoder's colour-remap flags.
///
/// @param bits bits per pixel of the display
/// @param red_mask red channel mask
/// @param green_mask green channel mask
/// @param blue_mask blue channel mask
/// @return a MovieFormat value; 0 for 8-bit and for unsupported formats
[[nodiscard]] uint32_t movie_pixel_format(
    int32_t bits, uint32_t red_mask, uint32_t green_mask, uint32_t blue_mask
) noexcept;

/// Copies RGB triples into a palette record.
///
/// Writes `count` colours. Each colour is three bytes, red then green then
/// blue. The palette's entries may sit at any offset and have any stride.
///
/// @tparam Palette record with an `entries` array of members r, g and b
/// @param[in,out] palette palette whose colours are replaced
/// @param rgb `count` RGB triples
/// @param count number of colours to copy
template <class Palette>
void copy_frame_palette(Palette& palette, const uint8_t* rgb, int32_t count) noexcept {
    for (int32_t i = 0; i < count; ++i) {
        palette.entries[i].r = rgb[i * 3];
        palette.entries[i].g = rgb[i * 3 + 1];
        palette.entries[i].b = rgb[i * 3 + 2];
    }
}

/// Copies a system palette and marks the colours a movie may replace.
///
/// The first `reserved_count` colours and the last `reserved_count` colours
/// get no flags. Every other colour gets `no_collapse`.
///
/// @tparam Palette record with an `entries` array of a flags member, and assignable
/// @param[out] destination palette that receives the copy and the flags
/// @param system palette to copy
/// @param count number of colours
/// @param reserved_count colours held at each end
/// @param no_collapse flag stored on a colour the movie may replace
template <class Palette>
void read_system_palette(
    Palette& destination,
    const Palette& system,
    int32_t count,
    int32_t reserved_count,
    uint8_t no_collapse
) noexcept {
    destination = system;
    for (int32_t i = 0; i < count; ++i) {
        const bool reserved = i < reserved_count || i >= count - reserved_count;
        destination.entries[i].flags = reserved ? 0 : no_collapse;
    }
}

/// Decodes and presents one frame.
///
/// When the policy checks focus, asks the window first, then returns while
/// the window lacks focus or the movie has stopped. With that check off,
/// returns once the movie has stopped. Otherwise copies a palette when the
/// policy and the decoder have one, centres the frame in the policy's
/// canvas, asks the presenter to show it, and either stops on the last frame
/// or advances.
///
/// `Frame` provides `pixels` (the first byte) and `pitch` (bytes per row),
/// at any offset. `Presenter` provides `apply_palette(Playback&, const uint8_t*)`
/// when a palette is copied, `activate(Frame&)` before the decode and
/// `present(Frame&)` after it.
///
/// @tparam Playback record with decoder, stopped and last_full_frame
/// @tparam Frame record with pixels and pitch
/// @tparam Presenter the caller's activate, present and palette steps
/// @param[in,out] movie playback record
/// @param input window input, used for the focus test
/// @param[in,out] frame frame the decoder writes
/// @param[in,out] presenter caller's show and palette steps
/// @param policy canvas, palette, focus and last-frame choices
/// @quirk A movie larger than the canvas centres with an unsigned shift, so
///     the origin wraps instead of going negative.
template <class Playback, class Frame, class Presenter>
void render_movie_frame(
    Playback& movie,
    const MovieInput& input,
    Frame& frame,
    Presenter& presenter,
    const MoviePolicy& policy
) noexcept {
    if (policy.check_focus != 0 && input.focused != nullptr &&
        (input.focused(input.user) == 0 || movie.stopped != 0)) {
        return;
    }
    if (movie.stopped != 0) {
        return;
    }
    const auto& decoder = movie.decoder;
    if (policy.copy_palette != 0 && decoder.frame_palette != nullptr) {
        if (const uint8_t* rgb = decoder.frame_palette(decoder.user)) {
            presenter.apply_palette(movie, rgb);
        }
    }
    presenter.activate(frame);
    const int32_t height = decoder.height != nullptr ? decoder.height(decoder.user) : 0;
    int32_t origin_y = 0;
    if (policy.canvas_height != 0) {
        origin_y = static_cast<int32_t>(static_cast<uint32_t>(policy.canvas_height - height) >> 1);
    }
    int32_t origin_x = 0;
    if (policy.canvas_width != 0) {
        const int32_t width = decoder.width != nullptr ? decoder.width(decoder.user) : 0;
        origin_x = static_cast<int32_t>(static_cast<uint32_t>(policy.canvas_width - width) >> 1);
    }
    if (decoder.decode_frame != nullptr) {
        decoder.decode_frame(decoder.user, frame.pixels, frame.pitch, origin_x, origin_y);
    }
    presenter.present(frame);
    const int32_t index = decoder.frame_index != nullptr ? decoder.frame_index(decoder.user) : 0;
    if (decoder.full_frame_updated != nullptr && decoder.full_frame_updated(decoder.user) != 0) {
        movie.last_full_frame = index + 1;
    }
    const int32_t count = decoder.frame_count != nullptr ? decoder.frame_count(decoder.user) : 0;
    if (index + policy.last_index_offset == count) {
        movie.stopped = 1;
    } else if (decoder.next_frame != nullptr) {
        decoder.next_frame(decoder.user);
    }
}

/// Plays until the policy's end or a stop key.
///
/// Each pass polls once. With nothing waiting, draws a frame when it is due
/// and otherwise runs the policy's not-due hook. A stop key clears the screen,
/// sets the stopped word, asks to leave, and returns, each only as that key
/// asks. A key that clears the screen before any pass found nothing waiting
/// also waits for the frame and draws it. Any other event leaves playback
/// running.
///
/// @tparam Playback record with decoder and stopped
/// @tparam Frame record render_movie_frame draws into
/// @tparam Presenter the caller's show and palette steps
/// @param[in,out] movie playback record
/// @param input window input polled between frames
/// @param[in,out] frame frame the decoder writes
/// @param[in,out] presenter caller's show and palette steps
/// @param policy end rule, keys, canvas and palette choices
/// @return the stop key's result, or the policy's end result when playback
///     reaches the policy's end
template <class Playback, class Frame, class Presenter>
int32_t play_movie(
    Playback& movie,
    const MovieInput& input,
    Frame& frame,
    Presenter& presenter,
    const MoviePolicy& policy
) noexcept {
    const auto still_running = [&movie, &policy]() noexcept {
        if (movie.stopped != 0) {
            return false;
        }
        if (policy.end != PlaybackEnd::until_number_reaches_count) {
            return true;
        }
        const int32_t index = movie.decoder.frame_index != nullptr
                                  ? movie.decoder.frame_index(movie.decoder.user)
                                  : 0;
        const int32_t count = movie.decoder.frame_count != nullptr
                                  ? movie.decoder.frame_count(movie.decoder.user)
                                  : 0;
        return index != count;
    };
    int32_t result = policy.end_result;
    bool found_nothing_waiting = false;
    while (still_running()) {
        const MovieEvent event = input.poll != nullptr ? input.poll(input.user) : MovieEvent::none;
        if (event == MovieEvent::none) {
            found_nothing_waiting = true;
            if (movie.decoder.wait == nullptr || movie.decoder.wait(movie.decoder.user) == 0) {
                render_movie_frame(movie, input, frame, presenter, policy);
            } else if (policy.when_not_due != nullptr) {
                policy.when_not_due(policy.when_not_due_user);
            }
            continue;
        }
        const int32_t counted =
            policy.stop_key_count < max_stop_keys ? policy.stop_key_count : max_stop_keys;
        const StopKey* key = nullptr;
        for (int32_t i = 0; i < counted; ++i) {
            if (policy.stop_keys[i].event == event) {
                key = &policy.stop_keys[i];
                break;
            }
        }
        if (key == nullptr) {
            continue;
        }
        if (key->clears_screen != 0) {
            if (policy.clear_screen != nullptr) {
                policy.clear_screen(policy.clear_screen_user);
            }
            if (!found_nothing_waiting) {
                while (movie.decoder.wait != nullptr &&
                       movie.decoder.wait(movie.decoder.user) != 0) {
                }
                render_movie_frame(movie, input, frame, presenter, policy);
            }
        }
        if (key->set_stopped != 0) {
            movie.stopped = 1;
        }
        if (key->quits != 0 && input.request_quit != nullptr) {
            input.request_quit(input.user);
        }
        if (key->returns_now != 0) {
            return key->result;
        }
        result = key->result;
    }
    return result;
}

} // namespace oa::media::playback

namespace oa::media {
// Callers write oa::media::movie. The declarations sit one name deeper so a
// game's own movie entry points can use the same words.
namespace movie = playback;
} // namespace oa::media
