// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window's place for a frame, the colours of a 1-5-5-5 sample, and a
// snapshot's bytes.

#include "oa/present/output.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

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

// A five-bit channel repeats its top three bits below it and a six-bit one
// its top two, so nothing and full stay 0 and 255.
void the_channels_widen_by_their_top_bits() {
    using namespace oa::present::output;
    OA_CHECK(widen_five_bits(0) == 0);
    OA_CHECK(widen_five_bits(1) == 8);
    OA_CHECK(widen_five_bits(16) == 132);
    OA_CHECK(widen_five_bits(22) == 181);
    OA_CHECK(widen_five_bits(31) == 255);
    OA_CHECK(widen_six_bits(0) == 0);
    OA_CHECK(widen_six_bits(1) == 4);
    OA_CHECK(widen_six_bits(32) == 130);
    OA_CHECK(widen_six_bits(62) == 251);
    OA_CHECK(widen_six_bits(63) == 255);
}

// The two colours of a 1-5-5-5 sample: each channel widened, and the sample
// as a 5-6-5 display shows it, green's low bit clear. Bit 15 changes
// neither.
void a_sample_has_two_display_colours() {
    using namespace oa::present::output;
    OA_CHECK(rgb1555_display(0x0000) == 0xff000000u);
    OA_CHECK(rgb1555_display(0x8000) == 0xff000000u);
    OA_CHECK(rgb1555_display(0x7fff) == 0xffffffffu);
    OA_CHECK(rgb1555_display(0xffff) == 0xffffffffu);
    OA_CHECK(rgb1555_display(0x0421) == 0xff080808u);
    OA_CHECK(rgb1555_display(0x4210) == 0xff848484u);
    OA_CHECK(rgb1555_display(0x7c00) == 0xffff0000u);
    OA_CHECK(rgb1555_display(0x03e0) == 0xff00ff00u);
    OA_CHECK(rgb1555_display(0x001f) == 0xff0000ffu);

    OA_CHECK(rgb1555_as_rgb565(0x0000) == 0x0000);
    OA_CHECK(rgb1555_as_rgb565(0x8000) == 0x0000);
    OA_CHECK(rgb1555_as_rgb565(0x7c00) == 0xf800);
    OA_CHECK(rgb1555_as_rgb565(0x03e0) == 0x07c0);
    OA_CHECK(rgb1555_as_rgb565(0x001f) == 0x001f);
    OA_CHECK(rgb1555_as_rgb565(0x7fff) == 0xffdf);
    OA_CHECK(rgb1555_as_rgb565(0x0421) == 0x0841);

    OA_CHECK(rgb565_display(0xffff) == 0xffffffffu);
    OA_CHECK(rgb565_display(0x07e0) == 0xff00ff00u);
    OA_CHECK(rgb565_display(0x0020) == 0xff000400u);
    OA_CHECK(rgb565_display(0x8410) == 0xff848284u);

    OA_CHECK(rgb1555_rgb565_display(0x7fff) == 0xfffffbffu);
    OA_CHECK(rgb1555_rgb565_display(0xffff) == 0xfffffbffu);
    OA_CHECK(rgb1555_rgb565_display(0x03e0) == 0xff00fb00u);
    OA_CHECK(rgb1555_rgb565_display(0x4210) == 0xff848284u);
    OA_CHECK(rgb1555_rgb565_display(0x7c00) == 0xffff0000u);
    OA_CHECK(rgb1555_rgb565_display(0x001f) == 0xff0000ffu);
    OA_CHECK(rgb1555_rgb565_display(0x0000) == 0xff000000u);

    const Channels top = rgb1555_top_bits(0x7fff);
    OA_CHECK(top.red == 0xf8 && top.green == 0xf8 && top.blue == 0xf8);
    const Channels red = rgb1555_top_bits(0xfc00);
    OA_CHECK(red.red == 0xf8 && red.green == 0x00 && red.blue == 0x00);
    const Channels mixed = rgb1555_top_bits(0x0443);
    OA_CHECK(mixed.red == 0x08 && mixed.green == 0x10 && mixed.blue == 0x18);
}

std::filesystem::path scratch_file(const char* name) {
    std::mt19937 generator{std::random_device{}()};
    return std::filesystem::temp_directory_path() /
           (std::string(name) + "-" + std::to_string(generator()) + ".ppm");
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A snapshot is its header and three bytes a pixel, red first: RGB rows as
// they are, 32-bit words without their top byte; the bytes between a row's
// pixels and the next row are not written.
void a_snapshot_is_its_rows() {
    using oa::present::output::SnapshotFormat;
    using oa::present::output::write_ppm_snapshot;
    const std::filesystem::path path = scratch_file("oa-present-output-snapshot");

    // Two pixels a row, rows 8 bytes apart.
    const uint8_t rgb[] = {
        0x01,
        0x02,
        0x03,
        0x04,
        0x05,
        0x06,
        0xee,
        0xee,
        0x07,
        0x08,
        0x09,
        0x0a,
        0x0b,
        0x0c,
        0xee,
        0xee
    };
    OA_CHECK(write_ppm_snapshot(path, rgb, 8, 2, 2, SnapshotFormat::rgb24));
    OA_CHECK(
        read_file(path) == std::string("P6\n2 2\n255\n") +
                               std::string("\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c", 12)
    );

    // Two words a row, rows 12 bytes apart.
    const uint32_t words[] = {
        0xffff0000u, 0x0000ff00u, 0xeeeeeeeeu, 0x800000ffu, 0x12848586u, 0xeeeeeeeeu
    };
    uint8_t word_bytes[sizeof words];
    std::memcpy(word_bytes, words, sizeof words);
    OA_CHECK(write_ppm_snapshot(path, word_bytes, 12, 2, 2, SnapshotFormat::xrgb8888));
    OA_CHECK(
        read_file(path) == std::string("P6\n2 2\n255\n") +
                               std::string("\xff\x00\x00\x00\xff\x00\x00\x00\xff\x84\x85\x86", 12)
    );

    // A picture with no pixels is its header; the file is replaced.
    OA_CHECK(write_ppm_snapshot(path, nullptr, 0, 0, 0, SnapshotFormat::rgb24));
    OA_CHECK(read_file(path) == "P6\n0 0\n255\n");
    OA_CHECK(write_ppm_snapshot(path, rgb, 8, 2, 0, SnapshotFormat::xrgb8888));
    OA_CHECK(read_file(path) == "P6\n2 0\n255\n");
    std::filesystem::remove(path);

    // Sizes below zero, no rows where there are pixels, and rows closer
    // together than their pixels write no file.
    OA_CHECK(!write_ppm_snapshot(path, rgb, 8, -1, 2, SnapshotFormat::rgb24));
    OA_CHECK(!write_ppm_snapshot(path, rgb, 8, 2, -1, SnapshotFormat::rgb24));
    OA_CHECK(!write_ppm_snapshot(path, nullptr, 8, 2, 2, SnapshotFormat::rgb24));
    OA_CHECK(!write_ppm_snapshot(path, rgb, 5, 2, 2, SnapshotFormat::rgb24));
    OA_CHECK(!write_ppm_snapshot(path, word_bytes, 7, 2, 2, SnapshotFormat::xrgb8888));
    OA_CHECK(!std::filesystem::exists(path));
    // Rows exactly their pixels apart are written.
    OA_CHECK(write_ppm_snapshot(path, rgb, 6, 2, 1, SnapshotFormat::rgb24));
    OA_CHECK(write_ppm_snapshot(path, word_bytes, 8, 2, 1, SnapshotFormat::xrgb8888));
    std::filesystem::remove(path);
    // A file that cannot be made is reported.
    OA_CHECK(!write_ppm_snapshot(
        std::filesystem::temp_directory_path() / "no-such-folder-here" / "x.ppm",
        rgb,
        8,
        2,
        2,
        SnapshotFormat::rgb24
    ));
}

} // namespace

int main() {
    the_place_matches_the_window();
    the_channels_widen_by_their_top_bits();
    a_sample_has_two_display_colours();
    a_snapshot_is_its_rows();
    return oa::test::check_exit_status();
}
