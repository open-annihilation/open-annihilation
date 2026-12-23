// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Total Annihilation's in-game movie on its 8-bit surfaces. The play loop is
// the shared one; this header is the record, the presenter and the choices
// that movie uses.

#include "oa/media/movie_surface.hpp"
#include "oa/present/display.hpp"

#include <cstdint>

namespace oa::present::movie {

/// Colours in this game's movie palette.
inline constexpr int32_t movie_palette_colors = 256;

/// Colours held at each end of the palette, which a frame may not replace.
inline constexpr int32_t reserved_system_colors = 10;

/// Flag stored on a palette colour a frame may replace.
inline constexpr uint8_t palette_no_collapse = 0x04;

/// Height of the canvas an 8-bit movie is centred on, in rows.
inline constexpr int32_t movie_canvas_height = 480;

using oa::media::playback::MovieEvent;
using oa::media::playback::MovieFormat;
using oa::media::playback::MovieInput;
using oa::media::playback::MoviePolicy;
using oa::media::playback::movie_format_8bit;
using oa::media::playback::movie_format_bgr565;
using oa::media::playback::movie_format_rgb555;
using oa::media::playback::movie_format_rgb565;
using oa::media::playback::movie_format_rgb655;

/// Opens, paces and decodes one movie. `open` takes the path and no flags.
struct MovieDecoder {
    void* user{};
    /// Opens a movie. Returns non-zero on success.
    int32_t (*open)(void* user, const char* path){};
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

/// One movie's playback, palette included.
struct MoviePlayback {
    MovieDecoder decoder{};
    int32_t last_full_frame{}; ///< one past the last full-frame update
    int32_t stopped{};         ///< non-zero once playback should end
    Palette palette{};
    uint32_t format{};     ///< a MovieFormat value
    int32_t owns_device{}; ///< cleared by open and close; never read
};

/// This game's choices: draw through the last frame, centre it on the
/// 480-line canvas, copy the palette, honour focus, and stop on a character
/// or a quit key.
inline constexpr MoviePolicy eight_bit_policy{
    oa::media::playback::PlaybackEnd::until_stopped,
    1,
    0,
    movie_canvas_height,
    0,
    1,
    1,
    {
        {MovieEvent::key_char, 1, 0, 0, 1},
        {MovieEvent::quit_key, 1, 1, 1, 1},
    },
    2,
    nullptr,
    nullptr,
};

/// Opens a movie and sets its sound on or off.
///
/// Clears the stopped word and the full-frame counter first. Runs `simulate`
/// once when it is set and `simulate_rate` is not 0, then asks the decoder
/// to open `path`.
///
/// @param[in,out] movie playback record whose decoder opens the file
/// @param path movie file path
/// @param sound non-zero to play the movie's sound track
/// @param simulate_rate rate passed to `simulate`; 0 skips the call
/// @param simulate pacing hook run once before opening; null skips the call
/// @return 1 when the movie opened, 0 when it cannot be opened
int32_t open_movie(
    MoviePlayback& movie,
    const char* path,
    int32_t sound,
    int32_t simulate_rate,
    int32_t (*simulate)(int32_t rate)
) noexcept;

/// Closes the movie.
///
/// @param[in,out] movie playback record whose decoder closes
void close_movie(MoviePlayback& movie) noexcept;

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

/// Seeds the movie palette from the system palette.
///
/// The colours between the reserved ends are marked so a frame may replace
/// them. The reserved colours at each end get no flags.
///
/// @param[out] movie playback record whose palette is replaced
/// @param system system palette to copy
void read_system_palette(MoviePlayback& movie, const Palette& system) noexcept;

/// Loads the frame's RGB palette into the movie palette and the display.
///
/// @param[in,out] movie playback record whose palette colours are replaced
/// @param rgb 256 RGB triples
void copy_frame_palette(MoviePlayback& movie, const uint8_t* rgb) noexcept;

/// Clears the playback surface to colour 0.
///
/// @param[out] surface surface to clear
void clear_movie_surface(Surface* surface) noexcept;

/// Decodes and presents one frame onto the off-screen surface.
///
/// The frame is vertically centred on the 480-line canvas. Nothing is drawn
/// while the window lacks focus or the movie has stopped; focus is asked
/// first. The movie stops after its last frame has been drawn.
///
/// @param[in,out] movie playback record
/// @param input window input, used for the focus test
/// @param[in,out] offscreen 8-bit surface the frame is decoded into
void render_movie_frame(MoviePlayback& movie, const MovieInput& input, Surface& offscreen) noexcept;

/// Plays until the last frame or a character or quit key.
///
/// A quit key also asks the game to leave. A character key stops playback
/// and reports that the movie was skipped.
///
/// @param[in,out] movie playback record
/// @param input window input polled between frames
/// @param[in,out] offscreen 8-bit surface frames are decoded into
/// @return 1 when a character or quit key stopped the movie, 0 when it
///     played to the end
int32_t play_movie(MoviePlayback& movie, const MovieInput& input, Surface& offscreen) noexcept;

/// Presents one frame: palette, active surface, then the display.
struct MoviePresenter {
    /// Copies `rgb` into the movie palette and the display palette.
    ///
    /// @param[in,out] movie playback record whose palette is replaced
    /// @param rgb 256 RGB triples
    void apply_palette(MoviePlayback& movie, const uint8_t* rgb) { copy_frame_palette(movie, rgb); }

    /// Makes `frame` the surface the next draw presents.
    ///
    /// @param[in] frame surface to present from
    void activate(Surface& frame) { set_active_surface(&frame); }

    /// Presents the active surface.
    ///
    /// @param frame surface just decoded; the display presents its back buffer
    void present([[maybe_unused]] Surface& frame) { draw_frame(); }
};

} // namespace oa::present::movie
