// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A bench of a game that opens its own window (--bench): what the shell asks
// of it, and what it measured, which the shell writes in the lines every
// bench prints.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace oa::app {

/// The times of one presented frame, in milliseconds.
struct BenchFrameTimes {
    double frame{};   ///< from the end of the frame before to its own
    double work{};    ///< the same without a wait for the next frame to be due
    double sim{};     ///< its match ticks
    double draw{};    ///< its picture
    double present{}; ///< its upload and presentation
};

/// What a battle's measured span came to.
struct BattleBenchSpan {
    std::string label{};                   ///< the run's name
    std::vector<BenchFrameTimes> frames{}; ///< every frame, in order
    double seconds{};                      ///< how long the span took
    uint32_t ticks{};                      ///< the match ticks it played
    std::size_t turned{};                  ///< frames that showed the turned view
    /// Frames another renderer than the one asked for drew, or not turned
    /// when the view was.
    std::size_t fallback{};
    std::size_t away{};  ///< frames shown while another window had the keyboard
    bool offscreen{};    ///< no window was shown
    uint32_t end_tick{}; ///< the match tick at the span's end
    // What each side did through the span, the local player's first.
    std::array<uint64_t, 2> shots{};  ///< shots fired
    std::array<uint64_t, 2> damage{}; ///< damage the side's units took
    std::array<uint64_t, 2> deaths{}; ///< units the side lost
    std::array<int32_t, 2> units{};   ///< units each side has left
    int32_t drawn{};                  ///< units in the last frame
};

/// A battle measured by --bench: a fixed number of pictures drawn without a
/// window, or a span of match ticks played in one.
struct BattleBench {
    std::string label{};
    uint32_t warmup_ticks{};
    uint32_t warmup_frames{};
    uint32_t frames{};
    double yaw{}, pitch{}, zoom{}, turn_rate{}; ///< degrees, scale and degrees per second
    /// Starts or clears the shared scene timers.
    void (*reset)(bool on){};
    /// Returns the stage lines including the desktop walk and the live draw, in nanoseconds.
    std::string (*report)(uint32_t frames, uint64_t walk, uint64_t live){};

    /// The map the battle is played on in the game's window; empty for a
    /// fixed number of pictures, whose map --terrain names.
    std::string map{};
    uint32_t units_per_side{};    ///< the units each side fights with
    uint32_t measure_ticks{};     ///< the match ticks measured
    double measure_seconds{};     ///< the longest the warm-up and the span may each take
    uint32_t turn_ticks{};        ///< match ticks of one turn of the camera; 0 for a still one
    std::filesystem::path shot{}; ///< a PNG of the frame after the span; empty for none
    /// Returns the lines of a span played in the window, each with its end.
    std::string (*span_lines)(const BattleBenchSpan& span){};
};

} // namespace oa::app
