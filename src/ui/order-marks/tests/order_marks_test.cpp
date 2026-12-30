// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order marks over plain values, one case for each way the two games
// differ: how a path's length is summed, how a pip's share is worked out,
// and whether a pip that was not drawn advances the frame.
#include "oa/ui/order_marks.hpp"

#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>
#include <vector>

namespace {

namespace om = oa::ui::order_marks;

int failures = 0;

void check(
    bool passed,
    const std::string& message,
    std::source_location location = std::source_location::current()
) {
    if (passed)
        return;
    ++failures;
    std::cerr << location.file_name() << ':' << location.line() << ": " << message << '\n';
}

struct Pip {
    om::Point at{};
    int32_t frame{};
};

/// A straight path of 192 pixels along x, age 45: the first pip is half a
/// spacing in, and the pips lie 24, 72, 120 and 168 pixels along.
void check_pips_drawn() {
    std::vector<Pip> pips;
    om::walk_path_pips(
        {0, 0, 0},
        {192 << 16, 0, 0},
        45,
        {4, 3},
        om::SumOrder::x_first,
        [&](const om::Point& at, int32_t frame) {
            pips.push_back({at, frame});
            return true;
        }
    );
    check(pips.size() == 4, "four pips on 200 pixels");
    const int32_t along[] = {24, 72, 120, 168};
    // Age 45 at rate 3 starts on frame 15 % 4 = 3, then wraps.
    const int32_t frames[] = {3, 0, 1, 2};
    for (std::size_t i = 0; i < pips.size() && i < 4; ++i) {
        check(pips[i].at.x == along[i] << 16, "pip " + std::to_string(i) + " place");
        check(pips[i].frame == frames[i], "pip " + std::to_string(i) + " frame");
    }
}

/// A pip that is not drawn keeps the frame for the next one.
void check_pips_hidden() {
    std::vector<int32_t> frames;
    int32_t index = 0;
    om::walk_path_pips(
        {0, 0, 0},
        {200 << 16, 0, 0},
        0,
        {4, 1},
        om::SumOrder::z_first,
        [&](const om::Point&, int32_t frame) {
            frames.push_back(frame);
            return index++ % 2 == 1;
        }
    );
    const std::vector<int32_t> expected{0, 0, 1, 1, 2};
    check(frames == expected, "only drawn pips advance the frame");
}

/// Under one pixel, or with no frames, nothing is drawn.
void check_pips_none() {
    int calls = 0;
    const auto count = [&](const om::Point&, int32_t) { return ++calls, true; };
    om::walk_path_pips({0, 0, 0}, {0xffff, 0, 0}, 0, {4, 1}, om::SumOrder::x_first, count);
    om::walk_path_pips({0, 0, 0}, {200 << 16, 0, 0}, 0, {0, 1}, om::SumOrder::x_first, count);
    check(calls == 0, "no pips on a short path or an empty sequence");
}

/// A third of the way the share truncates; three by four by nought is five long.
void check_share() {
    check(om::pip_share(1 << 16, 3 << 16) == 21845, "a third");
    check(om::path_length({3 << 16, 0, 4 << 16}, om::SumOrder::z_first) == 5 << 16, "length");
    check(om::path_length({3 << 16, 0, 4 << 16}, om::SumOrder::x_first) == 5 << 16, "length");
}

/// The ring closes on its first point and is flattened vertically.
void check_ring() {
    const auto points = om::target_ring({100, 50}, 32);
    check(points[0].x == 132 && points[0].y == 50, "first point");
    check(points[16].x == points[0].x && points[16].y == points[0].y, "the ring closes");
    // A quarter turn is straight down, 0.89 of 32 truncated.
    check(points[4].x == 100 && points[4].y == 50 + 28, "a quarter turn");
}

/// A target out of sight is marked where it was last seen, once it was seen.
void check_target() {
    om::SeenTarget seen{};
    const om::Point shown{10 << 16, 7 << 16, 20 << 16};
    const om::Point place{11 << 16, 7 << 16, 21 << 16};
    auto at = om::target_point(shown, place, false, seen);
    check(at.x == shown.x && seen.latched && seen.x == 11 && seen.z == 21, "first sight");
    at = om::target_point(shown, {40 << 16, 9 << 16, 50 << 16}, false, seen);
    check(at.x == 11 << 16 && at.y == 9 << 16 && at.z == 21 << 16, "last seen place");
}

/// The target picture shows each frame for two rates.
void check_frame() {
    check(om::target_frame(13, {5, 3}) == 2, "frame at tick 13");
}

/// Circles round the target: area and coverage for each present slot, then the attack length.
void check_circles() {
    std::vector<std::string> labels;
    std::vector<uint32_t> radii;
    const std::array<om::TargetWeapon, 3> slots{
        om::TargetWeapon{true, 9, 4, 0},
        om::TargetWeapon{false, 7, 7, 7},
        om::TargetWeapon{true, 0, 0, 30},
    };
    om::target_circles(slots, 50, [&](uint32_t radius, const char* label, int32_t) {
        labels.emplace_back(label);
        radii.push_back(radius);
    });
    const std::vector<std::string> expected{
        "weapon 0 - area of effect", "weapon 2 - coverage", "attack length"
    };
    check(labels == expected, "circle labels");
    check(radii == std::vector<uint32_t>{4, 30, 50}, "circle radii");
}

/// The circle's point never sinks below its centre.
void check_circle_point() {
    const om::Point centre{0, (5 << 16) | 0x1234, 0};
    const auto low = om::circle_point(centre, 0, 10 << 16, [](const om::Point&) { return 2; });
    check(low.y == ((5 << 16) | 0x1234), "the centre's height");
    const auto high = om::circle_point(centre, 0, 10 << 16, [](const om::Point&) { return 9; });
    check(high.y == ((9 << 16) | 0x1234) && high.z == 10 << 16, "the ground's height");
    check(om::circle_segments(16) == 12, "segments");
}

} // namespace

int main() {
    check_pips_drawn();
    check_pips_hidden();
    check_pips_none();
    check_share();
    check_ring();
    check_target();
    check_frame();
    check_circles();
    check_circle_point();
    if (failures != 0) {
        std::cerr << failures << " checks failed\n";
        return 1;
    }
    return 0;
}
