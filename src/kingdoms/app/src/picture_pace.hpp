// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How fast the game has been drawing its pictures.
#pragma once

#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/present/model/overlay.hpp"

#include <chrono>
#include <cstdint>

namespace oa::kingdoms::app {

/// One measurement for the whole program. Every picture counts, whichever
/// screen it shows, so a battle opens with the count its menus and loading
/// left behind, and the model detail carries on from the battle before.
struct PicturePace {
    /// Counts the pictures of the second under way.
    media::video::DisplayTables display{};
    present::model::ModelRefresh refresh{};
    /// The time of the previous picture, in seconds. Zero means there was none.
    double last{};
    /// The pictures drawn in the last full second.
    uint32_t counted{};

    /// Counts one picture, before it is drawn.
    /// @param now seconds on any clock that only runs forward
    void sample(double now) {
        present::model::overlay::measure(refresh, last, now);
        last = now;
        counted =
            media::video::video_frame_rate(display, {.context = &now, .seconds = [](void* time) {
                                                         return *static_cast<double*>(time);
                                                     }});
    }

    /// Counts one picture now, on the machine's clock.
    void sample() {
        using Clock = std::chrono::steady_clock;
        static const auto origin = Clock::now();
        sample(std::chrono::duration<double>(Clock::now() - origin).count());
    }
};

/// The pace of a run whose ticks are counted out instead of timed, so that it
/// draws the same pictures on any machine. The values are the original game's,
/// drawing two ticks a picture. In 40 recorded skirmishes 13,824 pictures took
/// 27.3 ms each on average, and the average of the runs' own averages is 29.1.
struct FixedPace {
    static constexpr double picture_seconds = 0.028;

    /// A skirmish follows its load screen, drawn four or five times a second.
    /// The second being counted does not start with the match: the recorded
    /// matches reach its end at tick 28 at the median, so half of it is over.
    /// The screen before it drew its last picture one step before the first.
    PicturePace pace{
        .display = {.elapsed_ms = 500, .last_ms = 28, .frames = 2, .frame_rate = 5},
        .last = picture_seconds
    };
    uint32_t pictures{1};

    /// A chapter follows its briefing, where the waiting battle is drawn far
    /// more often and has already moved the detail and the redraws up.
    void follow_briefing() {
        pace.display.frame_rate = 131;
        pace.display.frames = 65;
        pace.refresh.detail_limit = 133;
        pace.refresh.rate = 125;
    }

    /// Counts the next picture.
    void step() { pace.sample(++pictures * picture_seconds); }
};

} // namespace oa::kingdoms::app
