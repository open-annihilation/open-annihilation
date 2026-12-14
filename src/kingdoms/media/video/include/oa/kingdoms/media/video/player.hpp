// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms movies: the paths they play, and the routines that have no body yet.
#pragma once

#include "oa/kingdoms/media/video/show.hpp"

#include <array>
#include <concepts>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::media::video {

/// Path of the movie the story button plays.
inline constexpr std::string_view intro_movie = "Movies\\intro.bik";

/// Path of the credits movie.
inline constexpr std::string_view credits_movie = "Movies\\Credits.bik";

/// Path of the victory movie.
inline constexpr std::string_view victory_movie = "Movies\\Victory.bik";

/// Path of the movie that follows the credits.
inline constexpr std::string_view post_credits_movie = "Movies\\PostTakCredits.bik";

/// Path of a side's movie. The side name replaces `%s`.
inline constexpr std::string_view side_movie_pattern = "Movies\\%s.bik";

/// Path of the load-screen movie.
inline constexpr std::string_view load_screen_movie = "Movies\\Gui\\Loadscreen.bik";

/// How many pieces the interface movie is stored as.
inline constexpr int interface_movie_pieces = 5;

/// Names the movie routines that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

/// Both the full player and each button slot own one clip.
template <class T>
concept MovieClip = std::same_as<T, KingdomsMoviePlayer> || std::same_as<T, MenuClip>;

#pragma pack(push, 1)

/// Picture dimensions and playback position of an open movie.
struct MovieInfo {
    uint32_t width{};
    uint32_t height{};
    uint8_t block_after_dimensions[8]{}; ///< carried by the decoder
    uint32_t count{};
    uint32_t frame{}; ///< one-based frame to decode
};

/// A corner of a textured movie rectangle, in screen pixels.
struct MovieVertex {
    float x{};
    float y{};
    float z{};
    float reciprocal_w{};
    uint32_t colour{};
    uint32_t highlight{};
    float u{};
    float v{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MovieInfo, 24);
OA_ASSERT_OFFSET(MovieInfo, width, 0);
OA_ASSERT_OFFSET(MovieInfo, height, 4);
OA_ASSERT_OFFSET(MovieInfo, block_after_dimensions, 8);
OA_ASSERT_OFFSET(MovieInfo, count, 16);
OA_ASSERT_OFFSET(MovieInfo, frame, 20);
OA_ASSERT_SIZE(MovieVertex, 32);
OA_ASSERT_OFFSET(MovieVertex, x, 0);
OA_ASSERT_OFFSET(MovieVertex, y, 4);
OA_ASSERT_OFFSET(MovieVertex, z, 8);
OA_ASSERT_OFFSET(MovieVertex, reciprocal_w, 12);
OA_ASSERT_OFFSET(MovieVertex, colour, 16);
OA_ASSERT_OFFSET(MovieVertex, highlight, 20);
OA_ASSERT_OFFSET(MovieVertex, u, 24);
OA_ASSERT_OFFSET(MovieVertex, v, 28);

using MovieQuad = std::array<MovieVertex, 4>;

/// Native storage belonging to one clip. The owner reserves a nonzero slot
/// for its pixels. The renderer may read them until the surface is released.
struct MovieStorage {
    MovieInfo movie{};
    oa_ref32 pixel_slot{};
    std::vector<uint16_t> pixels{};
};

/// Decoder and display services. Each missing service ends the program when used.
/// The display can be acquired recursively while drawing tiled pictures.
struct ClipMovieHooks {
    void* context{};
    uintptr_t sound_opener{}; ///< sound output selected for subsequent opens
    /// Selects the opener and the mission's audio driver. Required for setup.
    void (*select_sound)(void*, uintptr_t opener, uint32_t driver){};
    /// Opens a validated clip, fills its information and returns its slot or zero.
    oa_ref32 (*open)(void*, const char* path, uint32_t flags, MovieInfo& movie){};
    /// Closes the decoder slot before its display resources are released.
    void (*close)(void*, oa_ref32 movie){};
    /// Returns a nonzero word while the frame is early.
    int32_t (*wait)(void*, oa_ref32 movie){};
    /// Decodes the current frame and sends its samples to the selected output.
    void (*decode)(void*, oa_ref32 movie, MovieInfo& info){};
    /// Copies the decoded picture at a pixel origin with a byte pitch.
    void (*copy)(
        void*,
        oa_ref32 movie,
        std::span<uint16_t> pixels,
        uint32_t pitch,
        uint32_t height,
        uint32_t x,
        uint32_t y,
        uint32_t format
    ){};
    /// Advances the decoder and updates the one-based frame number.
    void (*next)(void*, oa_ref32 movie, MovieInfo& info){};
    /// Acquires the current display for the following calls.
    void (*begin)(void*){};
    /// Releases one acquisition of the current display.
    void (*end)(void*){};
    /// Returns the whole capability or dimension word for the selector.
    uint32_t (*query)(void*, uint32_t selector){};
    /// Sets a drawing state before copying the picture.
    void (*state)(void*, uint32_t selector){};
    /// Associates the pixels with a surface and returns its handle, or zero.
    int32_t (*create)(
        void*,
        uint32_t kind,
        uint32_t width,
        uint32_t height,
        std::span<const uint16_t> pixels,
        uint32_t flags
    ){};
    /// Refreshes the surface from the pixels supplied to create.
    void (*upload)(void*, int32_t surface){};
    /// Draws four corners in clockwise order, starting at the top left.
    void (*draw)(void*, int32_t surface, const MovieQuad& corners){};
    /// Releases the surface. Its owner clears the handle.
    void (*release)(void*, int32_t surface){};
};

/// Prepares a clip and selects the movie sound driver without opening a file.
///
/// @tparam Clip full player or button slot
/// @param[in,out] player clip whose picture and surface slots are cleared
/// @param driver mission sound driver
/// @param hooks sound selection service
/// @return the same clip, with its origin and any playback result preserved
template <MovieClip Clip>
Clip* video_open_bink_miles(Clip& player, uint32_t driver, const ClipMovieHooks& hooks);

namespace detail {

/// Closes a full player or a button slot using its owner's storage.
/// Release runs under the display lock. Leave sees the cleared surface.
/// Only the three shared resource fields are changed.
template <MovieClip Clip>
void close_movie_resources(Clip& player, auto close, auto release, auto leave, auto free_pixels) {
    if (player.bink != 0) {
        close(player.bink);
        player.bink = 0;
    }
    if (player.surface != 0) {
        release(player.surface);
        player.surface = 0;
        leave();
    }
    if (player.pixels != 0) {
        free_pixels(player.pixels);
        player.pixels = 0;
    }
}

} // namespace detail

/// Closes the decoder, releases the surface and frees its picture, in that order.
///
/// @tparam Clip full player or button slot
/// @param[in,out] player clip whose released slots are cleared
/// @param[in,out] storage clip's picture allocation
/// @param hooks decoder and display services
template <MovieClip Clip>
void video_close_bink_clip(Clip& player, MovieStorage& storage, const ClipMovieHooks& hooks);

/// Reads the length of a clip in frames.
///
/// @tparam Clip full player or button slot
/// @param player clip to query
/// @param movie information for the clip's decoder
/// @return frame count or zero for a closed clip
template <MovieClip Clip>
[[nodiscard]] uint32_t video_bink_frame_count(const Clip& player, const MovieInfo& movie) noexcept;

/// Reads the next frame to display.
///
/// @tparam Clip full player or button slot
/// @param player clip to query
/// @param movie information for the clip's decoder
/// @return one-based frame number or zero for a closed clip
template <MovieClip Clip>
[[nodiscard]] uint32_t video_bink_frame_number(const Clip& player, const MovieInfo& movie) noexcept;

/// Opens a menu clip in memory and decodes its first picture without drawing it.
///
/// @tparam Clip full player or button slot
/// @param[in,out] player clip that receives the origin even on failure
/// @param path movie file name
/// @param x left edge in pixels
/// @param y top edge in pixels
/// @param[in,out] storage clip's decoder information and picture allocation
/// @param hooks decoder and display services
/// @return one on success or zero if the file cannot be opened
template <MovieClip Clip>
[[nodiscard]] int32_t video_open_bink_clip(
    Clip& player,
    const char* path,
    int32_t x,
    int32_t y,
    MovieStorage& storage,
    const ClipMovieHooks& hooks
);

/// Draws a full-screen picture in tiles, centred on both axes.
///
/// @param player open movie
/// @param storage movie information and 16-bit picture
/// @param width screen width in pixels
/// @param height screen height in pixels
/// @param hooks display services
void video_upload_bink_frame(
    const KingdomsMoviePlayer& player,
    const MovieStorage& storage,
    uint32_t width,
    uint32_t height,
    const ClipMovieHooks& hooks
);

/// Draws a clip's entire picture in tiles starting at its saved origin.
///
/// @tparam Clip full player or button slot
/// @param player open clip
/// @param storage movie information and 16-bit picture
/// @param hooks display services
template <MovieClip Clip>
void video_upload_bink_rect(
    const Clip& player, const MovieStorage& storage, const ClipMovieHooks& hooks
);

/// Waits for a menu frame, draws it and advances the clip.
///
/// @tparam Clip full player or button slot
/// @param[in,out] player clip that remembers the last decoded frame
/// @param[in,out] storage open movie and its picture
/// @param reuse nonzero to reuse an already decoded frame
/// @param hooks decoder and display services
template <MovieClip Clip>
void video_present_bink_frame(
    Clip& player, MovieStorage& storage, uint8_t reuse, const ClipMovieHooks& hooks
);

/// Campaign services. An unset function ends the program if called.
struct CampaignMovieHooks {
    void* context{};
    /// Returns the mission's full mode word.
    int32_t (*mode)(void*, oa_ref32 mission){};
    /// Pauses the stream on the mission sound object when it has a stream.
    void (*pause)(void*, oa_ref32 sound, int32_t paused){};
    /// Reads the mission's side selector, an index into the match's sides.
    uint8_t (*side)(void*, oa_ref32 mission){};
    /// Returns a nonempty mission string, or null when its slot is empty.
    const char* (*slot)(void*, oa_ref32 mission, int32_t index){};
    /// Plays the path on the match's current player and returns its full result.
    int32_t (*play)(void*, const char* path){};
};

/// Sets the match phase, playing campaign movies on entry to phase one.
///
/// @param[in,out] game match with the side names, mission and phase
/// @param phase new phase, stored after both movie requests
/// @param hooks mission, stream and full-screen playback services
void video_play_named_movie(KingdomsGame& game, int32_t phase, const CampaignMovieHooks& hooks);

} // namespace oa::kingdoms::media::video
