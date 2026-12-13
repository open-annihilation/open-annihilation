// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window's place for a frame.

#include "oa/present/output.hpp"

#include "oa/test/check.hpp"

namespace {

using oa::present::output::Place;

void expect_place(const Place& got, float x, float y, float width, float height) {
    OA_CHECK(got.x == x);
    OA_CHECK(got.y == y);
    OA_CHECK(got.width == width);
    OA_CHECK(got.height == height);
}

void the_place_matches_the_window() {
    expect_place(
        oa::present::output::place(1920, 1080, 640, 480, false), 240.0F, 0.0F, 1440.0F, 1080.0F
    );
    expect_place(
        oa::present::output::place(1920, 1080, 640, 480, true), 320.0F, 60.0F, 1280.0F, 960.0F
    );
    expect_place(oa::present::output::place(640, 480, 640, 480, false), 0.0F, 0.0F, 640.0F, 480.0F);
    expect_place(oa::present::output::place(0, 480, 640, 480, false), 0.0F, 0.0F, 0.0F, 0.0F);
    expect_place(oa::present::output::place(10, 10, 0, 5, false), 0.0F, 0.0F, 0.0F, 0.0F);
    expect_place(oa::present::output::place(10, 10, 5, 0, false), 0.0F, 0.0F, 0.0F, 0.0F);
    // A window taller than the frame's shape centres it down.
    expect_place(
        oa::present::output::place(640, 960, 640, 480, false), 0.0F, 240.0F, 640.0F, 480.0F
    );
    // Whole steps never go below one: a small window cuts the frame's edges.
    expect_place(
        oa::present::output::place(320, 240, 640, 480, true), -160.0F, -120.0F, 640.0F, 480.0F
    );
    expect_place(
        oa::present::output::place(1300, 1000, 640, 480, true), 10.0F, 20.0F, 1280.0F, 960.0F
    );
}

} // namespace

int main() {
    the_place_matches_the_window();
    return oa::test::check_exit_status();
}
