// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette size, reserved colours and the clear colour of this game's movie,
// and what its open, close, frame and play calls do to the record, the
// decoder, the window and the display.

#include "oa/present/movie_surface.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/// Scripted decoder that keeps what each call was given.
struct Script {
    oa::present::movie::MoviePlayback* record = nullptr;
    int32_t open_result = 1;
    int32_t open_calls = 0;
    int32_t stopped_at_open = -1;
    int32_t last_full_frame_at_open = -1;
    int32_t sound_calls = 0;
    int32_t sound = -1;
    int32_t close_calls = 0;
    int32_t frame = 0;
    int32_t frames = 3;
    int32_t width = 320;
    int32_t height = 201;
    int32_t decode_calls = 0;
    int32_t decoded_x = -1;
    int32_t decoded_y = -1;
};

Script& script(void* user) {
    return *static_cast<Script*>(user);
}

oa::present::movie::MovieDecoder scripted_decoder(Script& movie) {
    oa::present::movie::MovieDecoder d;
    d.user = &movie;
    d.open = [](void* u, const char*) -> int32_t {
        Script& s = script(u);
        ++s.open_calls;
        s.stopped_at_open = s.record->stopped;
        s.last_full_frame_at_open = s.record->last_full_frame;
        return s.open_result;
    };
    d.close = [](void* u) { ++script(u).close_calls; };
    d.set_sound = [](void* u, int32_t enabled) {
        ++script(u).sound_calls;
        script(u).sound = enabled;
    };
    d.decode_frame = [](void* u, uint8_t* pixels, int32_t pitch, int32_t x, int32_t y) {
        Script& s = script(u);
        ++s.decode_calls;
        s.decoded_x = x;
        s.decoded_y = y;
        pixels[static_cast<std::ptrdiff_t>(y) * pitch + x] = 77;
    };
    d.next_frame = [](void* u) { ++script(u).frame; };
    d.frame_index = [](void* u) -> int32_t { return script(u).frame; };
    d.frame_count = [](void* u) -> int32_t { return script(u).frames; };
    d.width = [](void* u) -> int32_t { return script(u).width; };
    d.height = [](void* u) -> int32_t { return script(u).height; };
    return d;
}

/// The record the pacing hook reads, and what it saw there.
const oa::present::movie::MoviePlayback* paced_record = nullptr;
int32_t pacing_calls = 0;
int32_t pacing_rate = -1;
int32_t stopped_at_pacing = -1;
int32_t last_full_frame_at_pacing = -1;

int32_t pacing_hook(int32_t rate) {
    ++pacing_calls;
    pacing_rate = rate;
    stopped_at_pacing = paced_record->stopped;
    last_full_frame_at_pacing = paced_record->last_full_frame;
    return 0;
}

/// What the window was asked and told.
struct Window {
    int32_t focus = 1;
    int32_t focus_calls = 0;
    int32_t quit_requests = 0;
    int32_t polls = 0;
};

Window& window(void* user) {
    return *static_cast<Window*>(user);
}

int32_t shown_frames = 0;
int32_t shown_byte = -1;

void check_open_and_close() {
    Script movie;
    oa::present::movie::MoviePlayback playback;
    movie.record = &playback;
    playback.decoder = scripted_decoder(movie);
    playback.stopped = 1;
    playback.last_full_frame = 7;
    playback.owns_device = 5;
    paced_record = &playback;
    check(
        oa::present::movie::open_movie(playback, "movie.smk", 1, 30, pacing_hook) == 1 &&
            movie.open_calls == 1,
        "a movie the decoder opens reports 1"
    );
    check(
        pacing_calls == 1 && pacing_rate == 30 && stopped_at_pacing == 0 &&
            last_full_frame_at_pacing == 0,
        "the pacing hook runs on a record already cleared"
    );
    check(
        movie.stopped_at_open == 0 && movie.last_full_frame_at_open == 0,
        "the decoder opens on a record already cleared"
    );
    check(
        playback.stopped == 0 && playback.last_full_frame == 0 && playback.owns_device == 0,
        "an open clears the stopped word, the full-frame counter and the device word"
    );
    check(movie.sound_calls == 1 && movie.sound == 1, "sound 1 turns the sound track on");

    Script silent;
    oa::present::movie::MoviePlayback quiet;
    silent.record = &quiet;
    quiet.decoder = scripted_decoder(silent);
    check(
        oa::present::movie::open_movie(quiet, "movie.smk", 0, 0, nullptr) == 1 &&
            silent.sound_calls == 1 && silent.sound == 0,
        "sound 0 turns the sound track off"
    );

    Script missing;
    missing.open_result = 0;
    oa::present::movie::MoviePlayback failed;
    missing.record = &failed;
    failed.decoder = scripted_decoder(missing);
    failed.stopped = 1;
    failed.last_full_frame = 7;
    failed.owns_device = 5;
    check(
        oa::present::movie::open_movie(failed, "movie.smk", 1, 0, nullptr) == 0 &&
            missing.open_calls == 1 && missing.sound_calls == 0,
        "a movie the decoder cannot open reports 0 and sets no sound"
    );
    check(
        failed.stopped == 0 && failed.last_full_frame == 0 && failed.owns_device == 5,
        "a failed open clears the two playback words and keeps the device word"
    );

    playback.owns_device = 4;
    oa::present::movie::close_movie(playback);
    check(
        movie.close_calls == 1 && playback.owns_device == 0,
        "close calls the decoder once and clears the device word"
    );
}

void check_frame_and_keys() {
    oa::present::DisplayContext display;
    display.sink.present =
        [](void*, const uint8_t* pixels, int32_t pitch, int32_t, int32_t, const oa::Palette*) {
            ++shown_frames;
            shown_byte = pixels[static_cast<std::ptrdiff_t>(139) * pitch];
        };
    oa::present::bind_display(&display);
    oa::present::init_display(display, false);
    oa::present::OffscreenSurface offscreen;
    offscreen.width = 640;
    offscreen.height = 480;
    oa::present::create_offscreen_surface(offscreen);

    Script movie;
    oa::present::movie::MoviePlayback playback;
    movie.record = &playback;
    playback.decoder = scripted_decoder(movie);
    Window state;
    oa::present::movie::MovieInput input;
    input.user = &state;
    input.focused = [](void* u) -> int32_t {
        ++window(u).focus_calls;
        return window(u).focus;
    };
    input.request_quit = [](void* u) { ++window(u).quit_requests; };

    state.focus = 0;
    oa::present::movie::render_movie_frame(playback, input, offscreen.surface);
    check(
        state.focus_calls == 1 && shown_frames == 0 && movie.decode_calls == 0 &&
            movie.frame == 0 && playback.stopped == 0,
        "a window without focus shows nothing and keeps the frame number"
    );

    state.focus = 1;
    oa::present::movie::render_movie_frame(playback, input, offscreen.surface);
    check(
        movie.decode_calls == 1 && movie.decoded_x == 0,
        "a movie 320 wide is decoded at the left edge"
    );
    check(movie.decoded_y == 139, "a movie 201 rows high is decoded at row 139");
    check(
        shown_frames == 1 && shown_byte == 77 && offscreen.pixels[139 * 640] == 77,
        "the display shows the off-screen surface the frame was decoded into"
    );
    check(movie.frame == 1, "a shown frame moves the movie on");

    Script second;
    oa::present::movie::MoviePlayback quit;
    second.record = &quit;
    quit.decoder = scripted_decoder(second);
    Window leaving;
    oa::present::movie::MovieInput keys;
    keys.user = &leaving;
    keys.poll = [](void* u) {
        return ++window(u).polls == 1 ? oa::present::movie::MovieEvent::quit_key
                                      : oa::present::movie::MovieEvent::none;
    };
    keys.request_quit = [](void* u) { ++window(u).quit_requests; };
    const int32_t result = oa::present::movie::play_movie(quit, keys, offscreen.surface);
    check(
        result == 1 && leaving.quit_requests == 1 && leaving.polls == 1,
        "a quit key asks to leave once and reports the movie skipped"
    );
    check(
        second.decode_calls == 0 && second.frame == 0 && shown_frames == 1,
        "a quit key draws no frame"
    );

    oa::present::destroy_offscreen_surface(offscreen);
    oa::present::bind_display(nullptr);
}

} // namespace

int main() {
    oa::Palette system{};
    for (int32_t i = 0; i < 256; ++i) {
        system.entries[i].flags = 0x7f;
        system.entries[i].r = static_cast<uint8_t>(i);
    }
    oa::present::movie::MoviePlayback playback;
    oa::present::movie::read_system_palette(playback, system);
    check(
        playback.palette.entries[0].flags == 0 && playback.palette.entries[9].flags == 0 &&
            playback.palette.entries[10].flags == 0x04 &&
            playback.palette.entries[245].flags == 0x04 &&
            playback.palette.entries[246].flags == 0 && playback.palette.entries[255].flags == 0 &&
            playback.palette.entries[255].r == 255,
        "ten colours at each end of the 256-colour palette stay reserved"
    );

    uint8_t rgb[256 * 3]{};
    rgb[255 * 3] = 40;
    rgb[255 * 3 + 1] = 41;
    rgb[255 * 3 + 2] = 42;
    oa::present::movie::copy_frame_palette(playback, rgb);
    check(
        playback.palette.entries[255].r == 40 && playback.palette.entries[255].g == 41 &&
            playback.palette.entries[255].b == 42,
        "the frame palette copies all 256 colours"
    );

    uint8_t pixels[8]{};
    pixels[0] = 9;
    oa::Surface surface{};
    surface.pixels = pixels;
    surface.pitch = 4;
    surface.height = 2;
    surface.width = 4;
    oa::present::movie::clear_movie_surface(&surface);
    check(pixels[0] == 0 && pixels[4] == 0, "the movie surface clears to colour 0");

    check_open_and_close();
    check_frame_and_keys();

    if (failures != 0) {
        return 1;
    }
    std::puts("movie palette tests passed");
    return 0;
}
