// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips and campaign movie selection.

#include "oa/kingdoms/media/video.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::media::video {
namespace {

constexpr std::string_view k_pending[] = {
    "video_play_metagame_movie", // the file join accepts arbitrary piece lengths
};

constexpr int32_t no_frame = -1;
constexpr uint32_t in_memory = 0x100000;
constexpr uint32_t picture_surface = 2;
constexpr uint32_t white = 0xffffffff;
constexpr uint32_t rgb555 = 2;
constexpr uint32_t rgb565 = 3;

/// Requires a service at the point the movie uses it.
template <class Fn>
Fn* need(Fn* fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

/// Converts a wrapped screen coordinate to a signed pixel position.
float coordinate(uint32_t value) {
    return static_cast<float>(static_cast<int32_t>(value));
}

/// Draws the part of the texture ending at (u,v).
void draw_quad(
    const ClipMovieHooks& hooks,
    int32_t surface,
    float left,
    float top,
    float right,
    float bottom,
    float u,
    float v
) {
    const MovieQuad corners{{
        {left, top, 0, 1, white, 0, 0, 0},
        {right, top, 0, 1, white, 0, u, 0},
        {right, bottom, 0, 1, white, 0, u, v},
        {left, bottom, 0, 1, white, 0, 0, v},
    }};
    need(hooks.draw, "draw")(hooks.context, surface, corners);
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

template <MovieClip Clip>
Clip* video_open_bink_miles(Clip& player, uint32_t driver, const ClipMovieHooks& hooks) {
    player.bink = 0;
    player.pixels = 0;
    player.surface = 0;
    player.spare = no_frame;
    need(hooks.select_sound, "select_sound")(hooks.context, hooks.sound_opener, driver);
    return &player;
}

template <MovieClip Clip>
void video_close_bink_clip(Clip& player, MovieStorage& storage, const ClipMovieHooks& hooks) {
    detail::close_movie_resources(
        player,
        [&](oa_ref32 movie) { need(hooks.close, "close")(hooks.context, movie); },
        [&](int32_t surface) {
            need(hooks.begin, "begin")(hooks.context);
            need(hooks.release, "release")(hooks.context, surface);
        },
        [&] { need(hooks.end, "end")(hooks.context); },
        [&](oa_ref32) { std::vector<uint16_t>().swap(storage.pixels); }
    );
}

template <MovieClip Clip>
uint32_t video_bink_frame_count(const Clip& player, const MovieInfo& movie) noexcept {
    return player.bink == 0 ? 0 : movie.count;
}

template <MovieClip Clip>
uint32_t video_bink_frame_number(const Clip& player, const MovieInfo& movie) noexcept {
    return player.bink == 0 ? 0 : movie.frame;
}

template <MovieClip Clip>
int32_t video_open_bink_clip(
    Clip& player,
    const char* path,
    int32_t x,
    int32_t y,
    MovieStorage& storage,
    const ClipMovieHooks& hooks
) {
    constexpr uint32_t first_capability = 1;
    constexpr uint32_t second_capability = 2;
    constexpr uint32_t width_limit = 7;
    constexpr uint32_t height_limit = 8;
    player.spare = no_frame;
    player.locked = static_cast<uint32_t>(x);
    player.lock_arg = y;
    auto& movie = storage.movie;
    player.bink = need(hooks.open, "open")(hooks.context, path, in_memory, movie);
    if (player.bink == 0)
        return 0;

    storage.pixels.resize(movie.height * movie.width);
    player.pixels = storage.pixel_slot;
    need(hooks.begin, "begin")(hooks.context);
    auto* query = need(hooks.query, "query");
    if (query(hooks.context, first_capability) == 0 &&
        query(hooks.context, second_capability) == 0) {
        const uint32_t max_width = query(hooks.context, width_limit);
        if (movie.width <= max_width) {
            const uint32_t height = movie.height;
            if (height <= query(hooks.context, height_limit)) {
                player.surface = need(hooks.create, "create")(
                    hooks.context, picture_surface, movie.width, height, storage.pixels, 0
                );
            }
        }
    }
    movie.frame = 1;
    need(hooks.decode, "decode")(hooks.context, player.bink, movie);
    need(hooks.end, "end")(hooks.context);
    return 1;
}

template <MovieClip Clip>
void video_present_bink_frame(
    Clip& player, MovieStorage& storage, uint8_t reuse, const ClipMovieHooks& hooks
) {
    if (player.bink == 0)
        return;
    auto* wait = need(hooks.wait, "wait");
    while (wait(hooks.context, player.bink) != 0) {
    }
    auto& movie = storage.movie;
    if (static_cast<uint32_t>(player.spare) != movie.frame || reuse == 0) {
        need(hooks.decode, "decode")(hooks.context, player.bink, movie);
        player.spare = static_cast<int32_t>(movie.frame);
    }

    need(hooks.begin, "begin")(hooks.context);
    constexpr uint32_t first_state = 4;
    constexpr uint32_t second_state = 7;
    auto* state = need(hooks.state, "state");
    state(hooks.context, first_state);
    state(hooks.context, second_state);
    need(hooks.copy, "copy")(
        hooks.context,
        player.bink,
        storage.pixels,
        movie.width << 1,
        movie.height,
        0,
        0,
        player.surface == 0 ? rgb565 : rgb555
    );
    // A clip with no surface of its own is drawn from its pixels. The display
    // splits a picture into as many textures as its card needs.
    if (player.surface != 0)
        need(hooks.upload, "upload")(hooks.context, player.surface);
    const uint32_t left = player.locked;
    const uint32_t top = static_cast<uint32_t>(player.lock_arg);
    // The far edges of a whole picture use unsigned pixel positions.
    draw_quad(
        hooks,
        player.surface,
        coordinate(left),
        coordinate(top),
        static_cast<float>(left + movie.width),
        static_cast<float>(top + movie.height),
        1,
        1
    );
    need(hooks.next, "next")(hooks.context, player.bink, movie);
    need(hooks.end, "end")(hooks.context);
}

void video_play_named_movie(KingdomsGame& game, int32_t phase, const CampaignMovieHooks& hooks) {
    constexpr int32_t movie_phase = 1;
    constexpr int32_t campaign = 1;
    constexpr int32_t pause_stream = 1;
    constexpr int32_t follow_up = 7;
    if (phase == movie_phase && game.match_phase != movie_phase &&
        need(hooks.mode, "mode")(hooks.context, game.mission) == campaign) {
        if (game.mission_object != 0)
            need(hooks.pause, "pause")(hooks.context, game.mission_object, pause_stream);
        const uint8_t side = need(hooks.side, "side")(hooks.context, game.mission);
        char path[sizeof(game.sides[0].name) + side_movie_pattern.size()]{};
        std::snprintf(path, sizeof path, side_movie_pattern.data(), game.sides[side].name);
        auto* play = need(hooks.play, "play");
        const int32_t result = play(hooks.context, path);
        const char* extra = need(hooks.slot, "slot")(hooks.context, game.mission, follow_up);
        if (extra && result != OA_KINGDOMS_MOVIE_INTERRUPTED && *extra != '\0')
            play(hooks.context, extra);
    }
    game.match_phase = phase;
}

template KingdomsMoviePlayer*
video_open_bink_miles(KingdomsMoviePlayer&, uint32_t, const ClipMovieHooks&);
template MenuClip* video_open_bink_miles(MenuClip&, uint32_t, const ClipMovieHooks&);
template void video_close_bink_clip(KingdomsMoviePlayer&, MovieStorage&, const ClipMovieHooks&);
template void video_close_bink_clip(MenuClip&, MovieStorage&, const ClipMovieHooks&);
template uint32_t video_bink_frame_count(const KingdomsMoviePlayer&, const MovieInfo&) noexcept;
template uint32_t video_bink_frame_count(const MenuClip&, const MovieInfo&) noexcept;
template uint32_t video_bink_frame_number(const KingdomsMoviePlayer&, const MovieInfo&) noexcept;
template uint32_t video_bink_frame_number(const MenuClip&, const MovieInfo&) noexcept;
template int32_t video_open_bink_clip(
    KingdomsMoviePlayer&, const char*, int32_t, int32_t, MovieStorage&, const ClipMovieHooks&
);
template int32_t video_open_bink_clip(
    MenuClip&, const char*, int32_t, int32_t, MovieStorage&, const ClipMovieHooks&
);
template void
video_present_bink_frame(KingdomsMoviePlayer&, MovieStorage&, uint8_t, const ClipMovieHooks&);
template void video_present_bink_frame(MenuClip&, MovieStorage&, uint8_t, const ClipMovieHooks&);

} // namespace oa::kingdoms::media::video
