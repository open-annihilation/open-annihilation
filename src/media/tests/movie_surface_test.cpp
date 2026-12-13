// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movie playback on two records. One is the 8-bit surface. The other has a
// different size and different member offsets, and a different end rule,
// stride, keys and open flags.

#include "oa/media/movie_surface.hpp"

#include "oa/present/display.hpp"
#include "oa/present/palette_tables.hpp"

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

movie::MoviePolicy eight_bit_policy() {
    movie::MoviePolicy policy;
    policy.end = movie::PlaybackEnd::until_stopped;
    policy.last_index_offset = 1;
    policy.canvas_width = 0;
    policy.canvas_height = 480;
    policy.open_flags = 0;
    policy.copy_palette = 1;
    policy.check_focus = 1;
    policy.stop_keys[0] = {movie::MovieEvent::key_char, 1, 0, 0, 1};
    policy.stop_keys[1] = {movie::MovieEvent::quit_key, 1, 1, 1, 1};
    policy.stop_key_count = 2;
    return policy;
}

struct TaPresenter {
    oa::Palette palette{};
    int shown = 0;

    template <class Playback>
    void apply_palette(Playback&, const uint8_t* rgb) {
        movie::copy_frame_palette(palette, rgb, 256);
        if (oa::present::DisplayContext* display = oa::present::display_context()) {
            oa::present::apply_palette_entries(
                *display, palette.entries, 0, 256, display->device_palette
            );
        }
    }

    void activate(oa::Surface& frame) { oa::present::set_active_surface(&frame); }

    void present(oa::Surface&) {
        oa::present::draw_frame();
        ++shown;
    }
};

int presented = 0;
int simulated_rate = -1;

int32_t note_rate(int32_t rate) {
    simulated_rate = rate;
    return 0;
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

static_assert(sizeof(WidePlayback) != sizeof(movie::MoviePlayback));
static_assert(offsetof(WidePlayback, stopped) != offsetof(movie::MoviePlayback, stopped));
static_assert(offsetof(WidePlayback, decoder) != offsetof(movie::MoviePlayback, decoder));
static_assert(offsetof(WideFrame, pixels) != offsetof(oa::Surface, pixels));
static_assert(offsetof(WideFrame, pitch) != offsetof(oa::Surface, pitch));
static_assert(offsetof(WideColor, r) != offsetof(oa::PaletteEntry, r));

void play_eight_bit(
    oa::present::DisplayContext& display, oa::present::OffscreenSurface& offscreen
) {
    const movie::MoviePolicy policy = eight_bit_policy();
    TaPresenter presenter;
    FakeMovie movie;
    movie.rgb[5 * 3] = 99;
    movie.rgb[5 * 3 + 1] = 17;
    movie.rgb[5 * 3 + 2] = 28;
    movie::MoviePlayback playback;
    playback.owns_device = 4;
    playback.decoder = fake_decoder(movie);
    simulated_rate = -1;
    check(
        movie::open_movie(playback, "intro.smk", 1, 0, note_rate, policy.open_flags) == 1 &&
            movie.opened && movie.open_flags == 0 && movie.sound == 1 &&
            playback.owns_device == 0 && simulated_rate == -1,
        "movie opens with the caller's flags and sound"
    );
    movie::MovieInput input;
    check(
        movie::play_movie(playback, input, offscreen.surface, presenter, policy) == 0,
        "plays to the end without a skip"
    );
    check(
        presented == 3 && presenter.shown == 3 && playback.stopped == 1,
        "every frame presented once"
    );
    check(
        movie.decoded_y == 140 && movie.decoded_x == 0 && offscreen.pixels[140 * 640] == 12,
        "frames centred on the 480-line canvas"
    );
    check(
        presenter.palette.entries[5].r == 99 && presenter.palette.entries[5].g == 17 &&
            presenter.palette.entries[5].b == 28 && display.device_palette.entries[5].r == 99,
        "frame palette applied"
    );
    check(movie.frame == 2, "the last frame is drawn and not advanced past");

    movie::MoviePlayback skipped;
    FakeMovie second;
    skipped.decoder = fake_decoder(second);
    movie::MovieInput keys;
    keys.poll = [](void*) { return movie::MovieEvent::key_char; };
    TaPresenter skip_presenter;
    check(
        movie::play_movie(skipped, keys, offscreen.surface, skip_presenter, policy) == 1 &&
            second.frame == 0 && skip_presenter.shown == 0,
        "a character key skips the movie"
    );

    int polls = 0;
    movie::MoviePlayback clicked;
    FakeMovie third;
    clicked.decoder = fake_decoder(third);
    movie::MovieInput click;
    click.user = &polls;
    click.poll = [](void* user) {
        int& count = *static_cast<int*>(user);
        if (count++ == 0) {
            return movie::MovieEvent::other;
        }
        return movie::MovieEvent::none;
    };
    TaPresenter click_presenter;
    const int shown_before = presented;
    check(
        movie::play_movie(clicked, click, offscreen.surface, click_presenter, policy) == 0 &&
            presented == shown_before + 3,
        "an unlisted event does not stop playback"
    );

    int quits = 0;
    movie::MoviePlayback quitting;
    FakeMovie fourth;
    quitting.decoder = fake_decoder(fourth);
    movie::MovieInput quit;
    quit.user = &quits;
    quit.poll = [](void*) { return movie::MovieEvent::quit_key; };
    quit.request_quit = [](void* user) { ++*static_cast<int*>(user); };
    TaPresenter quit_presenter;
    check(
        movie::play_movie(quitting, quit, offscreen.surface, quit_presenter, policy) == 1 &&
            quits == 1 && fourth.frame == 0,
        "a quit key stops playback and asks to leave"
    );

    movie::MovieInput blurred;
    blurred.focused = [](void*) -> int32_t { return 0; };
    FakeMovie held;
    movie::MoviePlayback held_back;
    held_back.decoder = fake_decoder(held);
    TaPresenter held_presenter;
    movie::render_movie_frame(held_back, blurred, offscreen.surface, held_presenter, policy);
    check(
        held.decoded_y == -1 && held_presenter.shown == 0, "a window without focus draws nothing"
    );
    movie::MoviePolicy unfocused = policy;
    unfocused.check_focus = 0;
    movie::render_movie_frame(held_back, blurred, offscreen.surface, held_presenter, unfocused);
    check(
        held.decoded_y == 140 && held_presenter.shown == 1,
        "focus is skipped when the caller says so"
    );

    FakeMovie closed;
    closed.fail_open = true;
    movie::MoviePlayback rejected;
    rejected.decoder = fake_decoder(closed);
    simulated_rate = -1;
    check(
        movie::open_movie(rejected, "missing.smk", 1, 9, note_rate, 0) == 0 &&
            simulated_rate == 9 && closed.sound == -1 && closed.opened == false,
        "a missing movie returns 0 after the pacing hook"
    );
    movie::close_movie(playback);
    check(movie.closes == 1 && playback.owns_device == 0, "close releases the decoder");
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
    movie::close_movie(playback);
    check(movie.closes == 1, "close uses the wide record's decoder");
}

void check_palettes() {
    oa::Palette system{};
    for (int32_t i = 0; i < 256; ++i) {
        system.entries[i].flags = 0x7f;
    }
    oa::Palette copied;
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
    oa::Palette frame_palette{};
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

} // namespace

int main() {
    oa::present::DisplayContext display;
    display.sink.present =
        [](void*, const uint8_t*, int32_t, int32_t, int32_t, const oa::Palette*) { ++presented; };
    oa::present::bind_display(&display);
    oa::present::init_display(display, false);
    oa::present::OffscreenSurface offscreen;
    offscreen.width = 640;
    offscreen.height = 480;
    oa::present::create_offscreen_surface(offscreen);

    play_eight_bit(display, offscreen);
    check(
        movie::movie_pixel_format(16, 0xF800, 0x07E0, 0x001F) == movie::movie_format_rgb565 &&
            movie::movie_pixel_format(16, 0xF800, 0x07C0, 0x003F) == movie::movie_format_bgr565 &&
            movie::movie_pixel_format(16, 0x7C00, 0x03E0, 0x001F) == movie::movie_format_rgb555 &&
            movie::movie_pixel_format(16, 0xFC00, 0x03E0, 0x001F) == movie::movie_format_rgb655 &&
            movie::movie_pixel_format(16, 1, 2, 3) == 0 &&
            movie::movie_pixel_format(8, 0, 0, 0) == 0,
        "pixel format flags"
    );
    play_wide_record();
    check_palettes();

    oa::present::bind_display(nullptr);
    if (failures != 0) {
        return 1;
    }
    std::puts("movie surface tests passed");
    return 0;
}
