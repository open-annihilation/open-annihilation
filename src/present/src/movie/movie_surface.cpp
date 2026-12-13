// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/movie_surface.hpp"

#include "oa/present/palette_tables.hpp"

#include <cstdint>

namespace oa::present::movie {

namespace {

struct OpenSlot {
    int32_t (*open)(void* user, const char* path){};
    void* user{};
    void (*set_sound)(void* user, int32_t enabled){};
};

int32_t open_with_flags(void* user, const char* path, uint32_t) noexcept {
    OpenSlot& slot = *static_cast<OpenSlot*>(user);
    return slot.open(slot.user, path);
}

void forward_sound(void* user, int32_t enabled) noexcept {
    OpenSlot& slot = *static_cast<OpenSlot*>(user);
    slot.set_sound(slot.user, enabled);
}

/// Playback record the shared open routine writes. Its decoder takes flags;
/// the flags are not passed on to this game's decoder.
struct OpenView {
    oa::media::playback::MovieDecoder decoder{};
    int32_t last_full_frame{};
    int32_t stopped{};
    uint32_t format{};
    int32_t owns_device{};
};

} // namespace

int32_t open_movie(
    MoviePlayback& movie,
    const char* path,
    int32_t sound,
    int32_t simulate_rate,
    int32_t (*simulate)(int32_t rate)
) noexcept {
    OpenSlot slot{movie.decoder.open, movie.decoder.user, movie.decoder.set_sound};
    OpenView view;
    view.stopped = movie.stopped;
    view.last_full_frame = movie.last_full_frame;
    view.owns_device = movie.owns_device;
    if (movie.decoder.open != nullptr) {
        view.decoder.open = open_with_flags;
        view.decoder.user = &slot;
    }
    if (movie.decoder.set_sound != nullptr) {
        view.decoder.set_sound = forward_sound;
        view.decoder.user = &slot;
    }
    const int32_t opened = oa::media::playback::open_movie(
        view, path, sound, simulate_rate, simulate, eight_bit_policy.open_flags
    );
    movie.stopped = view.stopped;
    movie.last_full_frame = view.last_full_frame;
    movie.owns_device = view.owns_device;
    return opened;
}

void close_movie(MoviePlayback& movie) noexcept {
    oa::media::playback::close_movie(movie);
}

uint32_t movie_pixel_format(
    int32_t bits, uint32_t red_mask, uint32_t green_mask, uint32_t blue_mask
) noexcept {
    return oa::media::playback::movie_pixel_format(bits, red_mask, green_mask, blue_mask);
}

void read_system_palette(MoviePlayback& movie, const Palette& system) noexcept {
    oa::media::playback::read_system_palette(
        movie.palette, system, movie_palette_colors, reserved_system_colors, palette_no_collapse
    );
}

void copy_frame_palette(MoviePlayback& movie, const uint8_t* rgb) noexcept {
    oa::media::playback::copy_frame_palette(movie.palette, rgb, movie_palette_colors);
    if (DisplayContext* display = display_context()) {
        apply_palette_entries(
            *display, movie.palette.entries, 0, movie_palette_colors, display->device_palette
        );
    }
}

void clear_movie_surface(Surface* surface) noexcept {
    clear_surface(surface, 0);
}

void render_movie_frame(
    MoviePlayback& movie, const MovieInput& input, Surface& offscreen
) noexcept {
    MoviePresenter presenter;
    oa::media::playback::render_movie_frame(movie, input, offscreen, presenter, eight_bit_policy);
}

int32_t play_movie(MoviePlayback& movie, const MovieInput& input, Surface& offscreen) noexcept {
    MoviePresenter presenter;
    return oa::media::playback::play_movie(movie, input, offscreen, presenter, eight_bit_policy);
}

} // namespace oa::present::movie
