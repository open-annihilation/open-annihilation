// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A one-shape movie whose fill is red 200, 10, 10, and the choice of how the
// Atlas is opened. The movie's bytes are the file, and the colour is the
// colour written into that file.

#include "oa/formats/flash3/atlas.hpp"
#include "oa/formats/flash3.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <filesystem>

namespace {

// 8 by 8 stage, three frames at 12 a second, one red rectangle, background
// 9, 27, 9. The rectangle covers the stage, so every pixel is the fill.
constexpr std::array<uint8_t, 71> kMovie{
    70, 87,  83, 3,  71, 0,   0,   0,   72, 1,   64, 0,   80,  0,  0, 12,  3, 0,
    67, 2,   9,  27, 9,  158, 0,   1,   0,  72,  1,  64,  0,   80, 0, 1,   0, 200,
    10, 10,  0,  16, 12, 39,  122, 128, 1,  188, 0,  160, 223, 96, 0, 111, 0, 88,
    0,  134, 6,  6,  1,  0,   1,   0,   0,  64,  0,  64,  0,   64, 0, 0,   0,
};

void test_rectangle() {
    const oa::formats::flash3::Still still = oa::formats::flash3::draw_last_frame(kMovie);
    OA_CHECK(still.ok);
    OA_CHECK(still.width == 8);
    OA_CHECK(still.height == 8);
    OA_CHECK(still.frames == 3);
    OA_CHECK(still.rate == 12 * 256);
    OA_CHECK(still.rgb.size() == 8u * 8u * 3u);
    if (still.rgb.size() >= 3) {
        OA_CHECK(still.rgb[0] == 200);
        OA_CHECK(still.rgb[1] == 10);
        OA_CHECK(still.rgb[2] == 10);
    }
    OA_CHECK(oa::formats::flash3::about_seconds(250, 12 * 256) == 21);
    OA_CHECK(oa::formats::flash3::about_seconds(200, 12 * 256) == 17);
    OA_CHECK(oa::formats::flash3::about_seconds(170, 12 * 256) == 14);
    OA_CHECK(oa::formats::flash3::about_seconds(229, 12 * 256) == 19);
}

void test_open_kind() {
    using oa::formats::atlas::OpenKind;
    OA_CHECK(oa::formats::atlas::open_kind(false, false) == OpenKind::browser);
    OA_CHECK(oa::formats::atlas::open_kind(true, false) == OpenKind::web_view);
    OA_CHECK(oa::formats::atlas::open_kind(false, true) == OpenKind::game_mode_notice);
    OA_CHECK(oa::formats::atlas::open_kind(true, true) == OpenKind::game_mode_notice);
}

void test_pages_folder() {
    const std::filesystem::path folder = oa::formats::atlas::pages_folder("Application Support");
    OA_CHECK(folder == std::filesystem::path("Application Support") / "kingdoms-atlas");
}

void test_refuses_other_bytes() {
    const uint8_t text[] = {'C', 'W', 'S', 3, 0, 0, 0, 0};
    OA_CHECK(!oa::formats::flash3::draw_last_frame(text).ok);
}

} // namespace

int main() {
    test_rectangle();
    test_open_kind();
    test_pages_folder();
    test_refuses_other_bytes();
    return oa::test::check_exit_status();
}
