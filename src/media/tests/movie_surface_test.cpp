// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movie playback on a made-up record. Its size, member offsets, stride,
// end rule, keys and open flags are this test's, not a game's.

#include "oa/media/movie_surface.hpp"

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

namespace movie = oa::media::movie;

struct FakeMovie {
    int32_t frame = 0;
    int32_t frames = 3;
    int32_t decoded_x = -1;
    int32_t decoded_y = -1;
    int32_t decoded_pitch = -1;
    int32_t width_px = 0;
    int32_t height_px = 200;
    int32_t sound = -1;
    int32_t postpone = 0;
    int closes = 0;
    int full_on_frame = -1;
    uint32_t open_flags = 0xffffffffu;
    bool opened = false;
    bool fail_open = false;
    uint8_t rgb[256 * 3]{};
    uint8_t* pixels = nullptr;
    int32_t bytes_per_pixel = 1;
    uint8_t mark = 10;
};

FakeMovie& fake(void* user) {
    return *static_cast<FakeMovie*>(user);
}

movie::MovieDecoder fake_decoder(FakeMovie& movie) {
    movie::MovieDecoder decoder;
    decoder.user = &movie;
    decoder.open = [](void* user, const char*, uint32_t flags) -> int32_t {
        FakeMovie& movie = fake(user);
        movie.open_flags = flags;
        if (movie.fail_open) {
            return 0;
        }
        movie.opened = true;
        return 1;
    };
    decoder.close = [](void* user) { ++fake(user).closes; };
    decoder.set_sound = [](void* user, int32_t enabled) { fake(user).sound = enabled; };
    decoder.wait = [](void* user) -> int32_t {
        FakeMovie& movie = fake(user);
        if (movie.postpone > 0) {
            --movie.postpone;
            return 1;
        }
        return 0;
    };
    decoder.decode_frame = [](void* user, uint8_t* pixels, int32_t pitch, int32_t x, int32_t y) {
        FakeMovie& movie = fake(user);
        movie.decoded_x = x;
        movie.decoded_y = y;
        movie.decoded_pitch = pitch;
        const auto at = static_cast<std::ptrdiff_t>(y) * pitch +
                        static_cast<std::ptrdiff_t>(x) * movie.bytes_per_pixel;
        pixels[at] = static_cast<uint8_t>(movie.mark + movie.frame);
        if (movie.bytes_per_pixel > 1) {
            pixels[at + 1] = 0xAB;
        }
    };
    decoder.next_frame = [](void* user) { ++fake(user).frame; };
    decoder.frame_palette = [](void* user) -> const uint8_t* {
        return fake(user).frame == 0 ? fake(user).rgb : nullptr;
    };
    decoder.full_frame_updated = [](void* user) -> int32_t {
        const FakeMovie& movie = fake(user);
        return movie.full_on_frame >= 0 && movie.frame == movie.full_on_frame ? 1 : 0;
    };
    decoder.frame_index = [](void* user) -> int32_t { return fake(user).frame; };
    decoder.frame_count = [](void* user) -> int32_t { return fake(user).frames; };
    decoder.width = [](void* user) -> int32_t { return fake(user).width_px; };
    decoder.height = [](void* user) -> int32_t { return fake(user).height_px; };
    return decoder;
}

struct WidePlayback {
    uint8_t before_owns[24]{};
    int32_t owns_device{};
    uint8_t before_decoder[12]{};
    movie::MovieDecoder decoder{};
    uint8_t before_stopped[8]{};
    int32_t stopped{};
    uint8_t before_full[16]{};
    int32_t last_full_frame{};
    uint8_t tail[32]{};
};

struct WideFrame {
    uint8_t before_pixels[20]{};
    uint8_t* pixels{};
    uint8_t before_pitch[4]{};
    int32_t pitch{};
    uint8_t tail[8]{};
};

struct WidePresenter {
    int shown = 0;
    int palettes = 0;

    template <class Playback>
    void apply_palette(Playback&, const uint8_t*) {
        ++palettes;
    }

    void activate(WideFrame&) {}

    void present(WideFrame&) { ++shown; }
};

struct WideColor {
    uint8_t before[6]{};
    uint8_t r{};
    uint8_t g{};
    uint8_t b{};
    uint8_t flags{};
    uint8_t after[3]{};
};

struct WidePalette {
    uint8_t before[12]{};
    WideColor entries[4]{};
    uint8_t tail[8]{};
};

struct PlainColor {
    uint8_t r{};
    uint8_t g{};
    uint8_t b{};
    uint8_t flags{};
};

struct PlainPalette {
    PlainColor entries[256]{};
};

static_assert(sizeof(WidePlayback) != sizeof(movie::MoviePlayback));
static_assert(offsetof(WidePlayback, stopped) != offsetof(movie::MoviePlayback, stopped));
static_assert(offsetof(WidePlayback, decoder) != offsetof(movie::MoviePlayback, decoder));
static_assert(offsetof(WideFrame, pixels) != 0);
static_assert(offsetof(WideColor, r) != 0);

int simulated_rate = -1;

int32_t note_rate(int32_t rate) {
    simulated_rate = rate;
    return 0;
}

void play_wide_record() {
    movie::MoviePolicy policy;
    policy.end = movie::PlaybackEnd::until_number_reaches_count;
    policy.last_index_offset = 0;
    policy.canvas_width = 100;
    policy.canvas_height = 80;
    policy.open_flags = 0x51;
    policy.copy_palette = 0;
    policy.check_focus = 0;
    policy.stop_key_count = 0;
    int idle = 0;
    policy.when_not_due = [](void* user) { ++*static_cast<int*>(user); };
    policy.when_not_due_user = &idle;

    FakeMovie movie;
    movie.frame = 1;
    movie.frames = 4;
    movie.width_px = 40;
    movie.height_px = 20;
    movie.bytes_per_pixel = 2;
    movie.mark = 20;
    movie.postpone = 1;
    movie.full_on_frame = 1;
    movie.rgb[0] = 7;
    uint8_t bytes[96 * 80]{};
    WideFrame frame;
    frame.pixels = bytes;
    frame.pitch = 96;
    WidePlayback playback;
    playback.owns_device = 7;
    playback.stopped = 3;
    playback.last_full_frame = 11;
    playback.decoder = fake_decoder(movie);
    playback.decoder.frame_palette = [](void* user) -> const uint8_t* { return fake(user).rgb; };
    simulated_rate = -1;
    check(
        movie::open_movie(playback, "wide.clip", 0, 4, note_rate, policy.open_flags) == 1 &&
            movie.open_flags == 0x51 && movie.sound == 0 && playback.owns_device == 0 &&
            playback.stopped == 0 && playback.last_full_frame == 0 && simulated_rate == 4,
        "open takes the caller's flags on the wide record"
    );

    int polls = 0;
    movie::MovieInput input;
    input.user = &polls;
    input.focused = [](void*) -> int32_t { return 0; };
    input.poll = [](void* user) {
        int& count = *static_cast<int*>(user);
        if (count++ == 0) {
            return movie::MovieEvent::key_char;
        }
        return movie::MovieEvent::none;
    };
    WidePresenter presenter;
    check(
        movie::play_movie(playback, input, frame, presenter, policy) == 0 && presenter.shown == 3 &&
            presenter.palettes == 0 && idle == 1 && movie.frame == 4 && playback.stopped == 0 &&
            playback.last_full_frame == 2,
        "playback ends when the frame number reaches the count"
    );
    check(
        movie.decoded_x == 30 && movie.decoded_y == 30 && movie.decoded_pitch == 96 &&
            bytes[30 * 96 + 60] == 23 && bytes[30 * 96 + 61] == 0xAB,
        "the wide frame is centred on its own canvas and stride"
    );

    const int shown = presenter.shown;
    movie::render_movie_frame(playback, input, frame, presenter, policy);
    check(
        presenter.shown == shown + 1 && playback.stopped == 1 && movie.frame == 4 &&
            bytes[30 * 96 + 60] == 24,
        "drawing once the number equals the count sets stopped and does not advance"
    );

    FakeMovie alone;
    alone.frame = 1;
    alone.frames = 1;
    alone.height_px = 20;
    alone.width_px = 40;
    WidePlayback one;
    one.decoder = fake_decoder(alone);
    WideFrame one_frame;
    uint8_t one_bytes[96]{};
    one_frame.pixels = one_bytes;
    one_frame.pitch = 96;
    WidePresenter one_presenter;
    movie::MovieInput quiet;
    check(
        movie::play_movie(one, quiet, one_frame, one_presenter, policy) == 0 &&
            one_presenter.shown == 0 && alone.decoded_y == -1,
        "a one-frame movie draws nothing when the number already equals the count"
    );

    movie::MoviePolicy halt_policy = policy;
    halt_policy.stop_keys[0] = {movie::MovieEvent::key_char, 9, 0, 0, 1};
    halt_policy.stop_keys[1] = {movie::MovieEvent::quit_key, 9, 1, 1, 1};
    halt_policy.stop_keys[2] = {movie::MovieEvent::key_char, 9, 0, 0, 1};
    halt_policy.stop_keys[3] = {movie::MovieEvent::other, 2, 0, 1, 1};
    halt_policy.stop_key_count = 4;
    int quits = 0;
    FakeMovie stopped;
    stopped.frame = 1;
    stopped.frames = 4;
    WidePlayback halt;
    halt.decoder = fake_decoder(stopped);
    movie::MovieInput other;
    other.user = &quits;
    other.poll = [](void*) { return movie::MovieEvent::other; };
    other.request_quit = [](void* user) { ++*static_cast<int*>(user); };
    WidePresenter halt_presenter;
    check(
        movie::play_movie(halt, other, one_frame, halt_presenter, halt_policy) == 2 && quits == 0 &&
            halt.stopped == 1 && halt_presenter.shown == 0,
        "the caller's last stop key ends playback"
    );
    playback.owns_device = 4;
    movie::close_movie(playback);
    check(
        movie.closes == 1 && playback.owns_device == 0,
        "close uses the wide record's decoder and clears the device word"
    );

    FakeMovie voiced;
    WidePlayback voice;
    voice.decoder = fake_decoder(voiced);
    simulated_rate = -1;
    check(
        movie::open_movie(voice, "voice.clip", 1, 1, note_rate, 0) == 1 && voiced.sound == 1 &&
            simulated_rate == 1,
        "open turns sound on and runs a pacing rate of 1"
    );

    FakeMovie missing;
    missing.fail_open = true;
    WidePlayback rejected;
    rejected.owns_device = 5;
    rejected.decoder = fake_decoder(missing);
    simulated_rate = -1;
    check(
        movie::open_movie(rejected, "missing.clip", 1, 9, note_rate, 0) == 0 &&
            simulated_rate == 9 && missing.sound == -1 && !missing.opened &&
            rejected.owns_device == 5,
        "a missing movie returns 0 after the pacing hook"
    );
}

void check_focus_before_stopped() {
    FakeMovie movie;
    movie.height_px = 20;
    movie.width_px = 40;
    WidePlayback playback;
    playback.decoder = fake_decoder(movie);
    playback.stopped = 1;
    uint8_t bytes[64]{};
    WideFrame frame;
    frame.pixels = bytes;
    frame.pitch = 64;
    WidePresenter presenter;
    movie::MoviePolicy policy;
    policy.check_focus = 1;
    policy.canvas_width = 100;
    policy.canvas_height = 80;
    int calls = 0;
    movie::MovieInput input;
    input.user = &calls;
    input.focused = [](void* user) -> int32_t {
        ++*static_cast<int*>(user);
        return 1;
    };
    movie::render_movie_frame(playback, input, frame, presenter, policy);
    check(
        calls == 1 && presenter.shown == 0 && movie.decoded_y == -1,
        "a stopped movie asks about focus before it returns"
    );
    calls = 0;
    policy.check_focus = 0;
    movie::render_movie_frame(playback, input, frame, presenter, policy);
    check(
        calls == 0 && presenter.shown == 0, "a stopped movie skips focus when that choice is off"
    );

    playback.stopped = 0;
    calls = 0;
    policy.check_focus = 1;
    input.focused = [](void* user) -> int32_t {
        ++*static_cast<int*>(user);
        return 0;
    };
    movie::render_movie_frame(playback, input, frame, presenter, policy);
    check(
        calls == 1 && presenter.shown == 0 && movie.decoded_y == -1,
        "a window without focus draws nothing"
    );
}

void check_stop_key_rules() {
    movie::MoviePolicy policy;
    policy.end = movie::PlaybackEnd::until_number_reaches_count;
    policy.last_index_offset = 0;
    policy.canvas_width = 0;
    policy.canvas_height = 0;
    policy.copy_palette = 0;
    policy.check_focus = 0;
    policy.stop_keys[0] = {movie::MovieEvent::key_char, 4, 0, 0, 0};
    policy.stop_key_count = 1;

    FakeMovie movie;
    movie.frame = 1;
    movie.frames = 4;
    movie.height_px = 20;
    movie.width_px = 40;
    WidePlayback playback;
    playback.decoder = fake_decoder(movie);
    int polls = 0;
    movie::MovieInput input;
    input.user = &polls;
    input.poll = [](void* user) {
        int& count = *static_cast<int*>(user);
        if (count++ == 0) {
            return movie::MovieEvent::key_char;
        }
        return movie::MovieEvent::none;
    };
    uint8_t bytes[64]{};
    WideFrame frame;
    frame.pixels = bytes;
    frame.pitch = 64;
    WidePresenter presenter;
    const int32_t result = movie::play_movie(playback, input, frame, presenter, policy);
    check(playback.stopped == 0, "a stop key that does not set stopped leaves it clear");
    check(
        movie.frame == 4 && presenter.shown == 3,
        "a key that does not return now plays on to the frame count"
    );
    check(result == 4, "a key that does not return now reports its own result");
}

struct ClearedScreen {
    WidePresenter* presenter{};
    int clears = 0;
    int shown_at_clear = -1;
};

void check_end_result_and_screen_clear() {
    movie::MoviePolicy policy;
    policy.end = movie::PlaybackEnd::until_number_reaches_count;
    policy.stop_keys[0] = {movie::MovieEvent::key_char, 2, 0, 1, 0, 1};
    policy.stop_keys[1] = {movie::MovieEvent::system_key, 5, 0, 1, 0, 0};
    policy.stop_key_count = 2;
    policy.end_result = 7;
    policy.clear_screen = [](void* user) {
        auto& screen = *static_cast<ClearedScreen*>(user);
        ++screen.clears;
        screen.shown_at_clear = screen.presenter->shown;
    };
    uint8_t bytes[64]{};
    WideFrame frame;
    frame.pixels = bytes;
    frame.pitch = 64;

    struct Keys {
        int polls = 0;
        int key_on = -1;
        movie::MovieEvent key = movie::MovieEvent::key_char;
    };

    const auto poll = [](void* user) {
        Keys& keys = *static_cast<Keys*>(user);
        return keys.polls++ == keys.key_on ? keys.key : movie::MovieEvent::none;
    };
    const auto play =
        [&](Keys& keys, FakeMovie& movie, WidePresenter& presenter, ClearedScreen& screen) {
            movie.frame = 1;
            movie.frames = 4;
            movie.height_px = 0;
            WidePlayback playback;
            playback.decoder = fake_decoder(movie);
            movie::MovieInput input;
            input.user = &keys;
            input.poll = poll;
            screen.presenter = &presenter;
            policy.clear_screen_user = &screen;
            return movie::play_movie(playback, input, frame, presenter, policy);
        };

    {
        Keys keys;
        FakeMovie movie;
        WidePresenter presenter;
        ClearedScreen screen;
        check(
            play(keys, movie, presenter, screen) == 7 && presenter.shown == 3 && screen.clears == 0,
            "playback that reaches its end reports the policy's end result"
        );
    }
    {
        Keys keys;
        keys.key_on = 0;
        FakeMovie movie;
        movie.postpone = 2;
        WidePresenter presenter;
        ClearedScreen screen;
        check(
            play(keys, movie, presenter, screen) == 2 && screen.clears == 1 &&
                screen.shown_at_clear == 0 && movie.postpone == 0 && presenter.shown == 1 &&
                movie.frame == 2,
            "a clearing key before any quiet pass clears, waits for the frame and draws it"
        );
    }
    {
        Keys keys;
        keys.key_on = 1;
        FakeMovie movie;
        movie.postpone = 1;
        WidePresenter presenter;
        ClearedScreen screen;
        check(
            play(keys, movie, presenter, screen) == 2 && screen.clears == 1 &&
                presenter.shown == 0 && movie.frame == 1,
            "a quiet pass that only waited already counts: the clearing key draws nothing"
        );
    }
    {
        Keys keys;
        keys.key_on = 0;
        keys.key = movie::MovieEvent::system_key;
        FakeMovie movie;
        WidePresenter presenter;
        ClearedScreen screen;
        check(
            play(keys, movie, presenter, screen) == 5 && screen.clears == 0 && presenter.shown == 0,
            "a key that does not ask for a clear leaves the screen alone"
        );
    }
    {
        Keys keys;
        keys.key_on = 0;
        FakeMovie movie;
        WidePresenter presenter;
        ClearedScreen screen;
        policy.clear_screen = nullptr;
        check(
            play(keys, movie, presenter, screen) == 2 && screen.clears == 0 && presenter.shown == 1,
            "without a clear routine the clearing key still draws its frame"
        );
    }
}

void check_zero_canvas_height() {
    FakeMovie movie;
    movie.height_px = 20;
    movie.width_px = 40;
    WidePlayback playback;
    playback.decoder = fake_decoder(movie);
    movie::MoviePolicy policy;
    policy.canvas_height = 0;
    policy.canvas_width = 100;
    policy.check_focus = 0;
    uint8_t bytes[64]{};
    WideFrame frame;
    frame.pixels = bytes;
    frame.pitch = 64;
    WidePresenter presenter;
    movie::MovieInput input;
    movie::render_movie_frame(playback, input, frame, presenter, policy);
    check(
        movie.decoded_y == 0 && movie.decoded_x == 30,
        "a canvas height of zero leaves the vertical origin at zero"
    );
}

void check_palettes() {
    PlainPalette system{};
    for (int32_t i = 0; i < 256; ++i) {
        system.entries[i].flags = 0x7f;
    }
    PlainPalette copied;
    movie::read_system_palette(copied, system, 256, 10, 0x04);
    check(
        copied.entries[0].flags == 0 && copied.entries[9].flags == 0 &&
            copied.entries[10].flags == 0x04 && copied.entries[245].flags == 0x04 &&
            copied.entries[246].flags == 0 && copied.entries[255].flags == 0,
        "ten colours at each end of a 256-colour palette stay reserved"
    );

    uint8_t rgb[256 * 3]{};
    rgb[0] = 1;
    rgb[1] = 2;
    rgb[2] = 3;
    rgb[255 * 3] = 40;
    rgb[255 * 3 + 1] = 41;
    rgb[255 * 3 + 2] = 42;
    PlainPalette frame_palette{};
    movie::copy_frame_palette(frame_palette, rgb, 256);
    check(
        frame_palette.entries[0].r == 1 && frame_palette.entries[0].g == 2 &&
            frame_palette.entries[0].b == 3 && frame_palette.entries[255].r == 40 &&
            frame_palette.entries[255].g == 41 && frame_palette.entries[255].b == 42,
        "every colour of a 256-colour frame palette is copied"
    );

    WidePalette wide_system{};
    for (WideColor& color : wide_system.entries) {
        color.before[0] = 0xEE;
        color.flags = 0x7f;
    }
    WidePalette wide_copied;
    movie::read_system_palette(wide_copied, wide_system, 4, 1, 0x21);
    check(
        wide_copied.entries[0].flags == 0 && wide_copied.entries[1].flags == 0x21 &&
            wide_copied.entries[2].flags == 0x21 && wide_copied.entries[3].flags == 0 &&
            wide_copied.entries[1].before[0] == 0xEE,
        "palette flags follow the caller's colour size and reserved count"
    );

    uint8_t wide_rgb[9] = {4, 5, 6, 7, 8, 9, 1, 2, 3};
    WidePalette wide_frame{};
    wide_frame.entries[2].before[0] = 0xEE;
    wide_frame.entries[2].g = 0x5a;
    movie::copy_frame_palette(wide_frame, wide_rgb, 3);
    check(
        wide_frame.entries[2].before[0] == 0xEE && wide_frame.entries[2].r == 1 &&
            wide_frame.entries[2].g == 2 && wide_frame.entries[2].b == 3 &&
            wide_frame.entries[3].r == 0,
        "a frame palette write uses the caller's colour stride"
    );
}

void check_pixel_formats() {
    check(
        movie::movie_pixel_format(16, 0xF800, 0x07E0, 0x001F) == movie::movie_format_rgb565 &&
            movie::movie_pixel_format(16, 0xF800, 0x07C0, 0x003F) == movie::movie_format_bgr565 &&
            movie::movie_pixel_format(16, 0x7C00, 0x03E0, 0x001F) == movie::movie_format_rgb555 &&
            movie::movie_pixel_format(16, 0xFC00, 0x03E0, 0x001F) == movie::movie_format_rgb655 &&
            movie::movie_pixel_format(16, 1, 2, 3) == 0 &&
            movie::movie_pixel_format(8, 0, 0, 0) == 0,
        "pixel format flags"
    );
}

} // namespace

int main() {
    play_wide_record();
    check_focus_before_stopped();
    check_stop_key_rules();
    check_end_result_and_screen_clear();
    check_zero_canvas_height();
    check_pixel_formats();
    check_palettes();
    if (failures != 0) {
        return 1;
    }
    std::puts("movie surface tests passed");
    return 0;
}
