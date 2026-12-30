// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/media/video/show.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"

namespace oa::kingdoms::media::video {

using present::core::ImageBuffers;

#pragma pack(push, 1)

/// Display through the startup word following the physical memory size.
struct Display {
    DisplayTables state{};
    uint32_t physical_bytes{};
    uint32_t startup_tail{};
};

/// One periodic action. A negative period disables the action.
struct Countdown {
    oa_ref32 callback{};
    uint32_t argument{};
    int32_t period{};
    int32_t remaining{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(Display, 0x5f6);
OA_ASSERT_OFFSET(Display, state, 0);
OA_ASSERT_OFFSET(Display, physical_bytes, 0x5ee);
OA_ASSERT_OFFSET(Display, startup_tail, 0x5f2);
OA_ASSERT_SIZE(Countdown, 16);
OA_ASSERT_OFFSET(Countdown, callback, 0);
OA_ASSERT_OFFSET(Countdown, argument, 4);
OA_ASSERT_OFFSET(Countdown, period, 8);
OA_ASSERT_OFFSET(Countdown, remaining, 12);

/// Registration searches ten slots, including disabled entries.
struct Countdowns {
    Countdown slots[10]{};
    uint32_t count{};
    uint32_t last{};
};

/// Clock and periodic actions. Missing calls end the program when used.
struct ClockHooks {
    void* context{};
    /// Returns elapsed seconds from the platform's high-resolution clock.
    double (*seconds)(void*){};
    /// Resolves a callback reference and passes its one full argument.
    /// The action can change the period before the slot reloads.
    void (*expire)(void*, oa_ref32, uint32_t){};
};

/// Samples the clock, truncating to milliseconds before scaling.
/// @param display active display
/// @param clock time source
/// @return scaled ticks, with the product wrapping before division
[[nodiscard]] uint32_t
video_scale_display_clock(const DisplayTables& display, const ClockHooks& clock);

/// Disables all periods, clears the count and samples a new starting tick.
/// @param display active display
/// @param[in,out] timers periodic actions, retaining arguments and remaining times
/// @param clock time source
void video_reset_countdowns(
    const DisplayTables& display, Countdowns& timers, const ClockHooks& clock
);

/// Changes clock speed and resets all countdowns at the new speed.
/// @param[in,out] display active display
/// @param scale ticks per second
/// @param[in,out] timers periodic actions
/// @param clock time source
void video_set_time_scale(
    DisplayTables& display, uint32_t scale, Countdowns& timers, const ClockHooks& clock
);

/// Counts a frame and publishes the count after strictly more than a second.
/// @param[in,out] display frame counter and millisecond window
/// @param clock time source
/// @quirk A window longer than two seconds becomes exactly one second before the test.
void video_frame_rate_window(DisplayTables& display, const ClockHooks& clock);

/// Updates the frame window and reads the latest published value.
/// @param[in,out] display active display
/// @param clock time source
/// @return last published frame count
[[nodiscard]] uint32_t video_frame_rate(DisplayTables& display, const ClockHooks& clock);

} // namespace oa::kingdoms::media::video
