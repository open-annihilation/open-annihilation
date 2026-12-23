// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/media/video.hpp"

#include "oa/present/drawing/cursor.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <new>

namespace oa::kingdoms::media::video {
namespace {

namespace render = oa::kingdoms::present::core;

constexpr uint32_t initial_width = 640;
constexpr uint32_t initial_height = 480;
constexpr uint32_t table_mask = colour_table_shade | colour_table_alpha | colour_table_light |
                                colour_table_gray | colour_table_blue;
constexpr uint32_t closing = 32;
constexpr uint32_t memory_status_bytes = 32;
constexpr uint32_t get_trails = 94;
constexpr uint32_t set_trails = 93;
constexpr uint32_t update_profile = 1;
constexpr uint32_t key_capacity = 30;
constexpr uint32_t mouse_capacity = 20;
constexpr uint32_t intensity_bytes = 8192;
constexpr uint32_t blend_bytes = 65536;
constexpr uint32_t palette_bytes = 256;
constexpr uint32_t second_ms = 1000;
constexpr int32_t longest_window_ms = 2000;
constexpr uint32_t cursor_owner = 0x4d4f5553;
constexpr uint32_t cursor_stack_bytes = 32768;
constexpr int32_t cursor_priority = 2;
constexpr uint32_t cursor_interval_ms = 33;
constexpr uint32_t stop_attempts = 20;
constexpr uint32_t stop_interval_ms = 100;

/// Requires the service only on paths that need it.
template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

/// Truncates the scaled sample toward zero, retaining the low word across wraparound.
uint32_t milliseconds(const ClockHooks& clock) {
    const double seconds = need(clock.seconds, "seconds")(clock.context);
    return static_cast<uint32_t>(static_cast<int64_t>(seconds * second_ms));
}

/// Subtracts screen coordinates with 32-bit wraparound.
int32_t apart(int32_t position, int32_t origin) {
    return static_cast<int32_t>(static_cast<uint32_t>(position) - static_cast<uint32_t>(origin));
}

/// Gets the area up to but excluding the next column and row.
render::CursorArea area_at(int32_t x, int32_t y, int32_t width, int32_t height) {
    return {
        x,
        y,
        static_cast<int32_t>(static_cast<uint32_t>(x) + static_cast<uint32_t>(width)),
        static_cast<int32_t>(static_cast<uint32_t>(y) + static_cast<uint32_t>(height))
    };
}

/// Resolves a picture or surface the cursor draw needs.
template <class T>
T& cursor_record(const render::PictureAccess& access, oa_ref32 reference) {
    auto* found = need(access.resolve, "resolve picture reference")(access.context, reference);
    if (!found)
        not_implemented("resolve cursor record");
    return *reinterpret_cast<T*>(found);
}

/// Moves the drawn cursor to the pointer, keeping the screen under it where
/// the old and new places overlap, and tells the display both areas.
void move_drawn_cursor(DisplayTables& display, const CursorHooks& hooks) {
    namespace drawing = oa::present::drawing;
    const auto& access = hooks.pictures;
    render::CursorUpdate& update = *hooks.update;
    int32_t pointer_x{}, pointer_y{};
    need(hooks.input.position, "cursor position")(hooks.input.context, pointer_x, pointer_y);
    display.mouse.x = pointer_x;
    display.mouse.y = pointer_y;
    const auto& picture = cursor_record<render::Picture>(access, display.cursor);
    const int32_t x = apart(pointer_x, picture.origin_x);
    const int32_t y = apart(pointer_y, picture.origin_y);
    auto& saved = cursor_record<render::PictureSurface>(access, display.saved_cursor[0]);
    auto& capture = cursor_record<render::PictureSurface>(access, display.saved_cursor[1]);
    auto& composed = cursor_record<render::PictureSurface>(access, display.saved_cursor[2]);
    // The scratch surfaces take the picture's shape and keep their clips.
    const auto shaped = [&picture](render::PictureSurface& surface) {
        surface.width = picture.width;
        surface.height = picture.height;
        surface.pitch = picture.width;
    };
    shaped(capture);
    shaped(composed);
    update.first = area_at(display.cursor_x, display.cursor_y, saved.width, saved.height);
    update.second = area_at(x, y, picture.width, picture.height);
    auto target_plane = drawing::plane_of(access, update.target);
    auto saved_plane = drawing::plane_of(access, saved);
    auto capture_plane = drawing::plane_of(access, capture);
    auto composed_plane = drawing::plane_of(access, composed);
    int32_t saved_x = display.cursor_x;
    int32_t saved_y = display.cursor_y;
    drawing::move_cursor(
        target_plane,
        saved_plane,
        capture_plane,
        composed_plane,
        saved_x,
        saved_y,
        x,
        y,
        [&](drawing::Plane<uint8_t>&) {
            // The tree's draw reads the tables the display lists.
            render::CursorDisplay tables{};
            tables.alpha = display.alpha;
            render::reset_clip(composed, access);
            render::render_blit_frame_tree(
                composed,
                picture,
                picture.origin_x,
                picture.origin_y,
                0,
                access,
                tables,
                hooks.input
            );
        }
    );
    shaped(saved);
    display.cursor_x = saved_x;
    display.cursor_y = saved_y;
    render::end_cursor_update(update.target, update.first, &update.second);
}

/// Returns a null reference when an image cannot be allocated.
oa_ref32 reserve(ImageBuffers& buffers, std::size_t bytes) {
    try {
        return buffers.allocate(bytes);
    } catch (const std::bad_alloc&) {
        return 0;
    }
}

} // namespace

void video_free_movie_player(ImageBuffers& buffers, oa_ref32 player, const MovieHooks& hooks) {
    if (player) {
        auto* movie = reinterpret_cast<KingdomsMoviePlayer*>(buffers.bytes(player).data());
        video_close_bink(*movie, buffers, hooks);
        buffers.release(player);
    }
}

void video_close_bink(KingdomsMoviePlayer& player, ImageBuffers& buffers, const MovieHooks& hooks) {
    detail::close_movie_resources(
        player,
        [&](oa_ref32 movie) { need(hooks.close, "close")(hooks.context, movie); },
        [&](int32_t) {
            const auto owner = need(hooks.renderer, "renderer")(hooks.context);
            const auto driver = need(hooks.enter, "enter")(hooks.context, owner);
            need(hooks.release_surface, "release_surface")(hooks.context, driver, player);
        },
        [&] {
            const auto current = need(hooks.renderer, "renderer")(hooks.context);
            need(hooks.leave, "leave")(hooks.context, current);
        },
        [&](oa_ref32 pixels) { buffers.release(pixels); }
    );
}

void video_pause_bink(const KingdomsMoviePlayer& player, uint32_t state, const MovieHooks& hooks) {
    need(hooks.pause, "pause")(hooks.context, player.bink, state);
}

void video_reset_view_640x480(DisplayTables& display) noexcept {
    display.view_flags &= static_cast<uint16_t>(~table_mask);
    display.view_width = initial_width;
    display.view_height = initial_height;
    display.clip_left = 0;
    display.clip_top = 0;
    display.clip_right = initial_width - 1;
    display.clip_bottom = initial_height - 1;
    display.palette_scale = 1.0f;
}

uint32_t
video_store_display_size(DisplayTables& display, uint32_t width, uint32_t height) noexcept {
    display.width = width;
    display.height = height;
    return 1;
}

uint32_t video_init_display(
    Display*& active,
    Display& display,
    std::string_view caption,
    ImageBuffers& buffers,
    const ClockHooks& clock,
    const DisplayHooks& hooks
) {
    active = &display;
    auto& state = display.state;
    display.physical_bytes = need(hooks.memory, "memory")(hooks.context, memory_status_bytes);
    auto* trails = need(hooks.trails, "trails");
    trails(hooks.context, get_trails, 0, &active->state, update_profile);
    trails(hooks.context, set_trails, 0, nullptr, update_profile);
    const auto length = std::min(caption.size(), sizeof state.caption - 1);
    if (length)
        std::memcpy(state.caption, caption.data(), length);
    state.caption[length] = '\0';
    state.elapsed_ms = 0;
    state.last_ms = milliseconds(clock);
    state.frames = 0;
    state.frame_rate = 0;
    state.startup_words[0] = 0;
    state.startup_words[1] = 0;
    state.startup_words[2] = 0;
    display.startup_tail = 0;
    state.surface_ready = 0;
    state.colour_flags &= ~closing;
    need(hooks.keys, "keys")(hooks.context, state, key_capacity);
    need(hooks.mouse, "mouse")(hooks.context, state, mouse_capacity, 0);
    render::CursorDisplay cursor{};
    cursor.sample = state.mouse;
    render::restore_cursor_sample(cursor, {});
    state.mouse = cursor.sample;
    need(hooks.search, "search")(hooks.context, state);
    state.height = state.view_height;
    state.width = state.view_width;
    state.colour_flags = (state.colour_flags & ~table_mask) | (state.view_flags & table_mask);
    state.shade = (state.colour_flags & colour_table_shade) ? reserve(buffers, intensity_bytes) : 0;
    if (state.colour_flags & colour_table_alpha)
        state.alpha = reserve(buffers, blend_bytes);
    state.light = (state.colour_flags & colour_table_light) ? reserve(buffers, intensity_bytes) : 0;
    if (state.colour_flags & colour_table_gray)
        state.gray = reserve(buffers, palette_bytes);
    if (state.colour_flags & colour_table_blue)
        state.blue = reserve(buffers, palette_bytes);
    return 1;
}

uint32_t video_scale_display_clock(const DisplayTables& display, const ClockHooks& clock) {
    const uint32_t sample = milliseconds(clock);
    return sample * display.time_scale / second_ms;
}

void video_reset_countdowns(
    const DisplayTables& display, Countdowns& timers, const ClockHooks& clock
) {
    timers.count = 0;
    for (auto& slot : timers.slots)
        slot.period = -1;
    timers.last = video_scale_display_clock(display, clock);
}

void video_set_time_scale(
    DisplayTables& display, uint32_t scale, Countdowns& timers, const ClockHooks& clock
) {
    display.time_scale = scale;
    video_reset_countdowns(display, timers, clock);
}

void video_tick_countdowns(
    const DisplayTables& display, Countdowns& timers, const ClockHooks& clock
) {
    const auto now = video_scale_display_clock(display, clock);
    const uint32_t delta = now - timers.last;
    timers.last = video_scale_display_clock(display, clock);
    for (auto& slot : timers.slots) {
        if (slot.period < 0)
            continue;
        slot.remaining = static_cast<int32_t>(static_cast<uint32_t>(slot.remaining) - delta);
        if (slot.remaining <= 0) {
            need(clock.expire, "expire")(clock.context, slot.callback, slot.argument);
            slot.remaining = slot.period;
        }
    }
}

void video_frame_rate_window(DisplayTables& display, const ClockHooks& clock) {
    const auto sample = milliseconds(clock);
    const uint32_t elapsed = display.elapsed_ms + (sample - display.last_ms);
    display.last_ms = sample;
    display.elapsed_ms = elapsed;
    ++display.frames;
    if (static_cast<int32_t>(elapsed) > longest_window_ms)
        display.elapsed_ms = second_ms;
    if (static_cast<int32_t>(display.elapsed_ms) > static_cast<int32_t>(second_ms)) {
        display.frame_rate = display.frames;
        display.elapsed_ms -= second_ms;
        display.frames = 0;
    }
}

uint32_t video_frame_rate(DisplayTables& display, const ClockHooks& clock) {
    video_frame_rate_window(display, clock);
    return display.frame_rate;
}

void video_draw_cursor_thread(DisplayTables& display, CursorLock& lock, const CursorHooks& hooks) {
    const auto self = need(hooks.current, "current")(hooks.context);
    need(hooks.priority, "priority")(hooks.context, self, cursor_priority);
    for (;;) {
        {
            const std::lock_guard guard(lock.stop_mutex);
            if (display.stop_cursor) {
                display.stop_cursor = 0;
                return;
            }
        }
        const uint32_t deadline = cursor_interval_ms + milliseconds(hooks.clock);
        uint32_t previous{};
        while ((previous = lock.held.exchange(cursor_owner)) != 0) {
            if (lock.owner == cursor_owner)
                break;
            need(hooks.wait, "wait")(hooks.context, lock.event, UINT32_MAX);
        }
        if (!previous)
            lock.owner = cursor_owner;
        if (display.cursor) {
            if (!hooks.update)
                not_implemented("cursor update");
            // The worker owns only the position and saved origin. Leave the
            // input queue and worker control words with their writers.
            if (display.cursor_enabled && render::begin_cursor_update(hooks.update->target))
                move_drawn_cursor(display, hooks);
        }
        if (!previous) {
            lock.owner = 0;
            lock.held.exchange(0);
            need(hooks.signal, "signal")(hooks.context, lock.event);
        }
        const auto left = static_cast<int32_t>(deadline - milliseconds(hooks.clock));
        const uint32_t delay = left < 1 ? 1u : deadline - milliseconds(hooks.clock);
        need(hooks.sleep, "sleep")(hooks.context, delay);
    }
}

uint32_t
video_start_cursor_thread(DisplayTables& display, CursorLock& lock, const CursorHooks& hooks) {
    display.stop_cursor = 0;
    display.cursor_thread = need(hooks.start, "start")(
        hooks.context, video_draw_cursor_thread, cursor_stack_bytes, display, lock, hooks
    );
    if (!display.cursor_thread)
        return 0;
    display.cursor_started = 1;
    return 1;
}

uint32_t
video_stop_cursor_thread(DisplayTables& display, CursorLock& lock, const CursorHooks& hooks) {
    if (display.cursor_thread) {
        {
            const std::lock_guard guard(lock.stop_mutex);
            display.stop_cursor = 1;
        }
        for (uint32_t attempt = 0; attempt < stop_attempts; ++attempt) {
            need(hooks.sleep, "sleep")(hooks.context, stop_interval_ms);
            const std::lock_guard guard(lock.stop_mutex);
            if (!display.stop_cursor) {
                display.cursor_thread = 0;
                return 1;
            }
        }
        return 0;
    }
    return 1;
}

void video_release_display(
    DisplayTables& display, ImageBuffers& buffers, CursorLock& lock, const CursorHooks& hooks
) {
    if (!display.mouse_events)
        return;
    if (display.cursor_thread)
        (void)video_stop_cursor_thread(display, lock, hooks);
    for (auto i = std::size(display.saved_cursor); i != 0; --i) {
        const auto image = display.saved_cursor[i - 1];
        auto* data = image ? need(hooks.pictures.resolve, "resolve picture reference")(
                                 hooks.pictures.context, image
                             )
                           : nullptr;
        render::release_picture_surface(reinterpret_cast<render::PictureSurface*>(data));
    }
    buffers.release(display.mouse_events);
    display.mouse_events = 0;
}

} // namespace oa::kingdoms::media::video
