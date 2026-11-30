// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A camera tour: a showcase's, keyed to elapsed presentation seconds, and a
// bench view's, keyed to the match ticks of its measured span.
#pragma once

#include "stage_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

/// How the camera reaches the view named by a keyframe.
enum class ShowcaseTransition { move, cut };

/// What a tour's keys are timed by.
enum class TourClock {
    seconds, ///< a showcase's elapsed presentation seconds
    ticks    ///< whole match ticks from the start of a bench's measured span
};

/// One camera view at a time measured from the tour's start.
struct ShowcaseKeyframe {
    double at{};                     ///< the key's time, in the tour's clock
    ShowcaseTransition transition{}; ///< move from the preceding view, or cut at this time
    StageView view{};                ///< the camera at this time
};

/// The most text a showcase camera tour accepts, in bytes.
inline constexpr std::size_t max_showcase_tour_bytes = 65'536;
/// The most camera views a showcase tour accepts.
inline constexpr std::size_t max_showcase_tour_keyframes = 512;

/// Reads one "TIME cut|move X Z ZOOM YAW PITCH" camera view per line.
///
/// Blank lines and lines whose first nonspace character is # are skipped.
/// Times must start at zero, strictly increase, and fit within the positive
/// finite length; a tour timed by ticks takes whole ticks only. Camera values
/// follow read_stage_view's bounds. The output is replaced only when the
/// entire tour is valid, and error is cleared then. A showcase tour and a
/// bench view's tour are read by this one parser.
///
/// @param text the camera tour's text
/// @param clock what the times count: presentation seconds or match ticks
/// @param length the tour's length, in its clock
/// @param[out] out the parsed camera views, unchanged on failure
/// @param[out] error why the tour was refused, with a line number for a bad line
/// @return true when the complete tour was read
inline bool parse_camera_tour(
    std::string_view text,
    TourClock clock,
    double length,
    std::vector<ShowcaseKeyframe>& out,
    std::string& error
) {
    const bool ticks = clock == TourClock::ticks;
    const std::string unit = ticks ? "ticks" : "seconds";
    const std::string span = ticks ? "the measured ticks" : "the showcase duration";
    if (!std::isfinite(length) || length <= 0) {
        error = ticks ? "a camera tour needs measured ticks"
                      : "the showcase duration must be finite and positive";
        return false;
    }
    if (text.size() > max_showcase_tour_bytes) {
        error = "the camera tour exceeds its text limit";
        return false;
    }
    std::vector<ShowcaseKeyframe> parsed;
    std::istringstream input{std::string(text)};
    std::string text_line;
    for (std::size_t number = 1; std::getline(input, text_line); ++number) {
        std::istringstream line(text_line);
        line >> std::ws;
        if (line.eof() || line.peek() == '#')
            continue;
        const auto refuse = [&](std::string_view reason) {
            error = "line " + std::to_string(number) + ": " + std::string(reason);
            return false;
        };
        if (parsed.size() == max_showcase_tour_keyframes)
            return refuse("the camera tour exceeds its keyframe limit");
        ShowcaseKeyframe frame;
        std::string transition;
        if (!(line >> frame.at >> transition) || !std::isfinite(frame.at))
            return refuse("a camera view needs finite " + unit + " and a cut or move transition");
        if (ticks && frame.at != std::floor(frame.at))
            return refuse("camera view ticks must be whole ticks");
        if (frame.at < 0 || frame.at > length)
            return refuse("camera view " + unit + " must be within " + span);
        if (parsed.empty() ? frame.at != 0 : frame.at <= parsed.back().at)
            return refuse("camera view " + unit + " must start at zero and strictly increase");
        if (transition == "cut")
            frame.transition = ShowcaseTransition::cut;
        else if (transition == "move")
            frame.transition = ShowcaseTransition::move;
        else
            return refuse("a camera transition must be cut or move");
        if (!read_stage_view(line, frame.view))
            return refuse(
                "a camera view needs X Z ZOOM YAW PITCH with finite values and positive zoom"
            );
        parsed.push_back(frame);
    }
    if (parsed.empty()) {
        error = "the camera tour needs at least one camera view";
        return false;
    }
    out = std::move(parsed);
    error.clear();
    return true;
}

/// Reads a showcase's tour, timed by presentation seconds (parse_camera_tour).
///
/// @param text the camera tour's text
/// @param duration the showcase's duration, in presentation seconds
/// @param[out] out the parsed camera views, unchanged on failure
/// @param[out] error why the tour was refused, with a line number for a bad line
/// @return true when the complete tour was read
inline bool parse_showcase_tour(
    std::string_view text, double duration, std::vector<ShowcaseKeyframe>& out, std::string& error
) {
    return parse_camera_tour(text, TourClock::seconds, duration, out, error);
}

/// Samples a parsed camera tour without reading or changing the match.
///
/// Before the first view and after the last, that endpoint is held exactly.
/// A cut holds the preceding view until its keyframe's time, then jumps. A
/// move eases its fraction u with 3*u*u - 2*u*u*u, interpolates centre and
/// pitch linearly, zoom logarithmically, and yaw along the shortest wrapped
/// turn. Intermediate yaw may differ from a stored yaw by whole turns.
///
/// @param frames the views of a successfully parsed tour
/// @param elapsed the time in the tour's clock: elapsed presentation seconds,
///        or ticks into a bench's span with the part of a tick since its start
/// @return the camera, or no view for an empty tour or nonfinite elapsed time
inline std::optional<StageView>
sample_camera_tour(std::span<const ShowcaseKeyframe> frames, double elapsed) {
    if (frames.empty() || !std::isfinite(elapsed))
        return std::nullopt;
    if (elapsed <= frames.front().at)
        return frames.front().view;
    if (elapsed >= frames.back().at)
        return frames.back().view;
    const auto next = std::upper_bound(
        frames.begin(), frames.end(), elapsed, [](double at, const ShowcaseKeyframe& frame) {
            return at < frame.at;
        }
    );
    const auto& previous = *(next - 1);
    if (elapsed == previous.at || next->transition == ShowcaseTransition::cut)
        return previous.view;
    const double u = (elapsed - previous.at) / (next->at - previous.at);
    const double eased = u * u * (3 - 2 * u);
    const auto& from = previous.view;
    const auto& to = next->view;
    constexpr double full_turn = 360;
    const double yaw = std::remainder(from.yaw, full_turn);
    const double turn = std::remainder(std::remainder(to.yaw, full_turn) - yaw, full_turn);
    const double zoom = std::exp(std::lerp(std::log(from.zoom), std::log(to.zoom), eased));
    return StageView{
        std::lerp(from.centre_x, to.centre_x, eased),
        std::lerp(from.centre_z, to.centre_z, eased),
        std::clamp(zoom, std::min(from.zoom, to.zoom), std::max(from.zoom, to.zoom)),
        yaw + turn * eased,
        std::lerp(from.pitch, to.pitch, eased)
    };
}

/// Samples a showcase's tour at elapsed presentation seconds (sample_camera_tour).
///
/// @param frames the views of a successfully parsed tour
/// @param elapsed elapsed presentation seconds
/// @return the camera, or no view for an empty tour or nonfinite elapsed time
inline std::optional<StageView>
sample_showcase_tour(std::span<const ShowcaseKeyframe> frames, double elapsed) {
    return sample_camera_tour(frames, elapsed);
}

} // namespace oa::app
