// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/media/video/show.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"

#include <atomic>
#include <mutex>
#include <string_view>

namespace oa::kingdoms::media::video {

using present::core::ImageBuffers;

/// Movie services supplied by the frontend and renderer. Each missing service
/// ends the program when first needed.
struct MovieHooks {
    void* context{};
    /// Closes the movie handle. The player still holds it during the call.
    void (*close)(void*, oa_ref32){};
    /// Pauses or resumes the supplied movie, including a zero handle.
    void (*pause)(void*, oa_ref32, uint32_t){};
    /// Finds the current renderer owner, returning its full reference.
    oa_ref32 (*renderer)(void*){};
    /// Locks that owner and returns the active renderer reference.
    oa_ref32 (*enter)(void*, oa_ref32){};
    /// Releases the player's surface on the active renderer.
    void (*release_surface)(void*, oa_ref32, KingdomsMoviePlayer&){};
    /// Drops one lock on the owner after the surface slot is clear.
    void (*leave)(void*, oa_ref32){};
};

/// Closes and frees the match's player without clearing the match slot.
/// @param[in,out] buffers storage for the player and its pixels
/// @param player match slot, zero for no player
/// @param hooks movie and renderer services
void video_free_movie_player(ImageBuffers& buffers, oa_ref32 player, const MovieHooks& hooks);

/// Closes the movie, releases the surface under lock, then frees the pixels.
/// @param[in,out] player player whose three released slots are cleared
/// @param[in,out] buffers pixel storage
/// @param hooks movie and renderer services
void video_close_bink(KingdomsMoviePlayer& player, ImageBuffers& buffers, const MovieHooks& hooks);

/// Passes a pause request to the movie without changing the player.
/// @param player current player
/// @param state full pause word
/// @param hooks movie services
void video_pause_bink(const KingdomsMoviePlayer& player, uint32_t state, const MovieHooks& hooks);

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

/// Resets the view and inclusive clip, keeping the high view flags.
/// @param[in,out] display view and palette scale to reset
void video_reset_view_640x480(DisplayTables& display) noexcept;

/// Stores the active dimensions independently of the configured view.
/// @param[in,out] display active display
/// @param width horizontal pixels
/// @param height vertical pixels
/// @return one
[[nodiscard]] uint32_t
video_store_display_size(DisplayTables& display, uint32_t width, uint32_t height) noexcept;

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

/// Advances enabled timers in slot order, firing at most once per slot.
/// @param display active display
/// @param[in,out] timers periodic actions
/// @param clock time source and callback dispatcher
/// @quirk Uses a second clock sample for the next tick's starting time.
void video_tick_countdowns(
    const DisplayTables& display, Countdowns& timers, const ClockHooks& clock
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

/// Display setup services. Missing calls end the program when used.
struct DisplayHooks {
    void* context{};
    /// Returns physical memory in bytes for the supplied status record length.
    uint32_t (*memory)(void*, uint32_t){};
    /// Reads the trail count into the display or disables trails. The action,
    /// count and profile flag are full words. A null display means set.
    void (*trails)(void*, uint32_t, uint32_t, DisplayTables*, uint32_t){};
    /// Sets key capacity and resets the two ring indexes.
    void (*keys)(void*, DisplayTables&, uint32_t){};
    /// Allocates the mouse queue and saved images, with optional worker.
    void (*mouse)(void*, DisplayTables&, uint32_t, uint32_t){};
    /// Initializes the search root and stores its reference or zero.
    void (*search)(void*, DisplayTables&){};
};

/// Selects the display, prepares input, and builds the requested colour tables.
/// @param[out] active owner's current display
/// @param[in,out] display configured view and startup state
/// @param caption message caption, at most 127 bytes
/// @param[in,out] buffers storage shared with table and queue shutdown
/// @param clock time source
/// @param hooks platform, cursor and file services
/// @return one
[[nodiscard]] uint32_t video_init_display(
    Display*& active,
    Display& display,
    std::string_view caption,
    ImageBuffers& buffers,
    const ClockHooks& clock,
    const DisplayHooks& hooks
);

/// Synchronization shared with the display's drawing thread. The stop request
/// is packed, so its reads and writes use a separate mutex.
struct CursorLock {
    std::mutex stop_mutex{};
    std::atomic<uint32_t> owner{};
    std::atomic<uint32_t> held{};
    oa_ref32 event{};
};

struct CursorHooks;
using CursorWorker = void (*)(DisplayTables&, CursorLock&, const CursorHooks&);

/// Cursor services. Missing calls end the program when used. The worker
/// borrows the display, lock and services until it acknowledges shutdown.
struct CursorHooks {
    void* context{};
    /// Launches the worker with the given stack size in bytes and display.
    /// Returns a full word, one for success and zero for failure.
    uint32_t (*start)(
        void*, CursorWorker, uint32_t, DisplayTables&, CursorLock&, const CursorHooks&
    ){};
    /// Returns the current thread's reference.
    oa_ref32 (*current)(void*){};
    /// Sets that thread's priority, ignoring the result.
    void (*priority)(void*, oa_ref32, int32_t){};
    /// Waits for the lock event with the given millisecond timeout.
    void (*wait)(void*, oa_ref32, uint32_t){};
    /// Signals the lock event after the owner and lock are cleared.
    void (*signal)(void*, oa_ref32){};
    /// Sleeps for the supplied millisecond interval.
    void (*sleep)(void*, uint32_t){};
    /// Resolves pictures and saved surfaces. A missing resolver ends a draw or release.
    present::core::PictureAccess pictures{};
    /// Supplies the pointer position and any encoded runs for a draw.
    present::core::CursorHooks input{};
    /// Holds the current screen and receives damaged areas. Required for a draw.
    present::core::CursorUpdate* update{};
    ClockHooks clock{};
};

/// Resources belonging to the active display, independent of the settings
/// whose file search and colour tables are being closed.
struct DisplayOwner {
    Display& active;
    ImageBuffers& buffers;
    CursorLock& lock;
    const CursorHooks& cursor;
};

/// Draws the active cursor until asked to stop, then clears the request.
/// @param[in,out] display cursor and worker state
/// @param[in,out] lock shared drawing lock
/// @param hooks platform and drawing services
/// @quirk A positive delay is sampled again, without a second minimum check.
void video_draw_cursor_thread(DisplayTables& display, CursorLock& lock, const CursorHooks& hooks);

/// Clears the stop request and launches the drawing worker.
/// @param[in,out] display cursor and worker state
/// @param[in,out] lock shared drawing lock
/// @param hooks platform and drawing services
/// @return one on success, zero on failure
[[nodiscard]] uint32_t
video_start_cursor_thread(DisplayTables& display, CursorLock& lock, const CursorHooks& hooks);

/// Requests shutdown and waits up to twenty intervals for acknowledgement.
/// @param[in,out] display cursor and worker state
/// @param[in,out] lock shared drawing lock
/// @param hooks platform and drawing services
/// @return one if already stopped or acknowledged, zero on timeout
[[nodiscard]] uint32_t
video_stop_cursor_thread(DisplayTables& display, CursorLock& lock, const CursorHooks& hooks);

/// Stops the worker and releases saved images and the mouse event queue.
/// @param[in,out] display active display
/// @param[in,out] buffers queue storage
/// @param[in,out] lock shared drawing lock
/// @param hooks platform and drawing services
/// @quirk A stop timeout does not cancel release. An absent queue skips it entirely.
void video_release_display(
    DisplayTables& display, ImageBuffers& buffers, CursorLock& lock, const CursorHooks& hooks
);

} // namespace oa::kingdoms::media::video
