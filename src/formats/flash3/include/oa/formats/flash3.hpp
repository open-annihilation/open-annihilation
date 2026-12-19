// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The last frame of a Flash 3 movie: solid and bitmap shapes, and the places
// a button links to. Animated movies keep that one picture. One-frame maps
// keep a picture and a rectangle for each place.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa::formats::flash3 {

/// A place on the still that opens another page.
struct Link {
    /// Left and top of the place, in pixels of the still.
    int x0 = 0;
    int y0 = 0;
    /// Right and bottom, inclusive.
    int x1 = 0;
    int y1 = 0;
    /// Page the place opens, with slashes, relative to the movie's page.
    std::string url{};
};

/// The last frame drawn from a movie.
struct Still {
    /// True when the movie was read and the picture is `width` by `height`.
    bool ok = false;
    int width = 0;
    int height = 0;
    /// Frames the movie declares, counting the last one.
    int frames = 0;
    /// Frame rate in eighths of a frame per second. 12 frames a second is 3072.
    int rate = 0;
    /// Tightly packed rows of red, green and blue, top row first.
    std::vector<uint8_t> rgb{};
    /// Places drawn on the last frame, in row then column order.
    std::vector<Link> links{};
};

/// Draws the last frame of an uncompressed Flash 3 movie.
///
/// A compressed movie, a movie that is cut short, and bytes that are not a
/// movie come back with `ok` false and an empty picture. Sound is left out.
/// The picture is the stage size in the movie, in pixels.
///
/// @param bytes the whole movie
/// @return the last frame, or a still with `ok` false
[[nodiscard]] Still draw_last_frame(std::span<const uint8_t> bytes);

/// Whole seconds the movie runs, rounded to the nearest second.
///
/// @param frames frames the movie declares
/// @param rate frame rate in eighths, as `Still::rate`
/// @return 0 when the rate is not a positive number
[[nodiscard]] int about_seconds(int frames, int rate) noexcept;

} // namespace oa::formats::flash3
