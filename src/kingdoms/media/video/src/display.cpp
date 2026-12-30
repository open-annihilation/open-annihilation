// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/media/video.hpp"

namespace oa::kingdoms::media::video {

namespace {

constexpr uint32_t second_ms = 1000;
constexpr int32_t longest_window_ms = 2000;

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

} // namespace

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

} // namespace oa::kingdoms::media::video
