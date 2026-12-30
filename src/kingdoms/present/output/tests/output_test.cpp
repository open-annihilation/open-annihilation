// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms frame's samples: the game's own expansions for a picture file
// of the frame and for a 5-6-5 display, the colour the window shows, a
// picture drawn into a frame, and the picture file of a frame.

#include "oa/kingdoms/present/output.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/output/tests/cases/output_test.txt"
};
} // namespace

enum ConvertRowsBuffer : int8_t {
    convert_rows_backend,
    convert_rows_locked,
    convert_rows_samples,
    convert_rows_dest
};

struct ConvertRowsCase {
    const char* name{};
    oa::test::Ref backend_ref{};
    oa::test::Ref locked_ref{};
    int32_t backend_width{};
    oa::test::Ref backend_frame{};
    int32_t locked_height{};
    int32_t locked_pitch{};
    oa::test::Ref locked_surface{};
    bool paired_written{};
    uint8_t paired_after{};
    /// Index into convert_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& convert_rows_cases = reference_file.cases<ConvertRowsCase, 2>("convert_rows");
inline const auto& convert_rows_changes = reference_file.changes<24>("convert_rows");

enum WritePictureBuffer : int8_t {
    write_picture_backend,
    write_picture_path,
    write_picture_samples,
    write_picture_file,
    write_picture_row
};

struct WritePictureCase {
    const char* name{};
    oa::test::Ref backend_ref{};
    oa::test::Ref path_ref{};
    int32_t backend_width{};
    int32_t backend_height{};
    oa::test::Ref backend_frame{};
    uint32_t result{};
    /// The changed bytes, which this test does not read.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into write_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WritePictureCalled : uint8_t {
    write_picture_calls_open_file,
    write_picture_calls_write_file,
    write_picture_calls_file_pos,
    write_picture_calls_allocate,
    write_picture_calls_seek_file,
    write_picture_calls_release,
    write_picture_calls_close_file
};

inline const auto& write_picture_cases = reference_file.cases<WritePictureCase, 1>("write_picture");
inline const auto& write_picture_calls =
    reference_file.calls<WritePictureCalled, 4, 12>("write_picture");

namespace {
using oa::kingdoms::present::surface::Frame;

constexpr uint16_t kRowSamples[2][4] = {
    {0x001f, 0x03e0, 0xf800, 0x7fff},
    {0x801f, 0x83e0, 0x8800, 0x7fff},
};

void the_expansion_matches_the_rows() {
    OA_CHECK(convert_rows_cases[0].change_count == 8);
    OA_CHECK(convert_rows_cases[1].change_count == 16);
    const uint16_t* samples[2] = {kRowSamples[0], kRowSamples[0]};
    const int counts[2] = {4, 8};
    uint16_t second[8];
    for (int i = 0; i < 4; ++i) {
        second[i] = kRowSamples[0][i];
        second[i + 4] = kRowSamples[1][i];
    }
    samples[1] = second;
    for (int case_index = 0; case_index < 2; ++case_index) {
        const ConvertRowsCase& recorded = convert_rows_cases[case_index];
        OA_CHECK(recorded.backend_width == 4);
        for (int pixel = 0; pixel < counts[case_index]; ++pixel) {
            const oa::test::Change& low = convert_rows_changes[recorded.first_change + pixel * 2];
            const oa::test::Change& high =
                convert_rows_changes[recorded.first_change + pixel * 2 + 1];
            // Expand the two recorded display bytes independently of the frame sample.
            const uint32_t green = ((high.value & 7u) << 3) | (low.value >> 5);
            const auto shown =
                oa::kingdoms::present::output::display_rgb565(samples[case_index][pixel]);
            OA_CHECK(((shown >> 10) & 63u) == green);
            OA_CHECK(
                (shown & 0xffff00ffu) ==
                (oa::kingdoms::present::output::display_colour(samples[case_index][pixel]) &
                 0xffff00ffu)
            );
            OA_CHECK(low.buffer == convert_rows_dest);
            OA_CHECK(high.buffer == convert_rows_dest);
        }
    }

    const WritePictureCase& picture = write_picture_cases[0];
    OA_CHECK(picture.result == 1u);
    OA_CHECK(picture.call_count == 12);
    OA_CHECK(picture.change_count == 2);
    OA_CHECK(write_picture_calls[picture.first_call + 5].called == write_picture_calls_write_file);
    OA_CHECK(write_picture_calls[picture.first_call + 6].called == write_picture_calls_write_file);
}

// Every channel widened by repeating its top bits: black stays 0, full
// stays 255, and bit 15 changes nothing.
void the_window_colour_repeats_the_top_bits() {
    using oa::kingdoms::present::output::display_colour;
    OA_CHECK(display_colour(0x0000) == 0xff000000u);
    OA_CHECK(display_colour(0x8000) == 0xff000000u);
    OA_CHECK(display_colour(0x7fff) == 0xffffffffu);
    OA_CHECK(display_colour(0xffff) == 0xffffffffu);
    OA_CHECK(display_colour(0x0421) == 0xff080808u);
    OA_CHECK(display_colour(0x4210) == 0xff848484u);
    OA_CHECK(display_colour(0x7c00) == 0xffff0000u);
    OA_CHECK(display_colour(0x03e0) == 0xff00ff00u);
    OA_CHECK(display_colour(0x001f) == 0xff0000ffu);
    OA_CHECK(display_colour(0x0c63) == 0xff181818u);
    OA_CHECK(display_colour(0x5ad6) == 0xffb5b5b5u);
}

// A frame whose rows are wider than its pixels, numbered so each sample is
// its own.
Frame numbered(int32_t width, int32_t height, int32_t stride) {
    Frame frame(width, height, stride);
    for (int32_t i = 0; i < frame.pixel_count(); ++i)
        frame.pixels()[i] = static_cast<uint16_t>(0x0421 * (i % 31) + (i / 31));
    return frame;
}

void the_picture_is_clipped_to_the_frame() {
    Frame frame(4, 3);
    const Frame picture = numbered(3, 2, 3);
    oa::kingdoms::present::output::draw_picture(frame, picture, 2, 2);
    for (int32_t y = 0; y < 3; ++y)
        for (int32_t x = 0; x < 4; ++x) {
            const uint16_t want = (x >= 2 && y == 2) ? picture.pixels()[x - 2] : 0;
            OA_CHECK(frame.pixels()[y * 4 + x] == want);
        }
    Frame left(4, 3);
    oa::kingdoms::present::output::draw_picture(left, picture, -1, -1);
    for (int32_t y = 0; y < 3; ++y)
        for (int32_t x = 0; x < 4; ++x) {
            const uint16_t want = (x < 2 && y == 0) ? picture.pixels()[3 + 1 + x] : 0;
            OA_CHECK(left.pixels()[y * 4 + x] == want);
        }
    Frame whole(3, 2);
    oa::kingdoms::present::output::draw_picture(whole, picture, 0, 0);
    for (int32_t i = 0; i < 6; ++i)
        OA_CHECK(whole.pixels()[i] == picture.pixels()[i]);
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

void the_snapshot_is_the_window_colour() {
    // A stride wider than the frame: the picture holds the frame's columns only.
    Frame frame(2, 2, 3);
    frame.pixels()[0] = 0x7c00;
    frame.pixels()[1] = 0x83e0;
    frame.pixels()[2] = 0x7fff;
    frame.pixels()[3] = 0x001f;
    frame.pixels()[4] = 0x4210;
    frame.pixels()[5] = 0x7fff;
    const std::filesystem::path path = scratch_file("oa-kingdoms-output-snapshot");
    OA_CHECK(oa::kingdoms::present::output::write_snapshot(path, frame));
    const std::string expected =
        std::string("P6\n2 2\n255\n") +
        std::string("\xff\x00\x00\x00\xff\x00\x00\x00\xff\x84\x84\x84", 12);
    OA_CHECK(read_file(path) == expected);
    std::filesystem::remove(path);

    const std::vector<uint8_t> words{0x03, 0x02, 0x01, 0xff, 0x06, 0x05, 0x04, 0x00};
    OA_CHECK(oa::kingdoms::present::output::write_picture(path, 2, 1, words.data(), 8));
    OA_CHECK(
        read_file(path) ==
        std::string("P6\n2 1\n255\n") + std::string("\x01\x02\x03\x04\x05\x06", 6)
    );
    std::filesystem::remove(path);

    const Frame empty(0, 0);
    OA_CHECK(!oa::kingdoms::present::output::write_snapshot(path, empty));
    OA_CHECK(!std::filesystem::exists(path));
    OA_CHECK(!oa::kingdoms::present::output::write_picture(path, 0, 1, words.data(), 8));
    OA_CHECK(!oa::kingdoms::present::output::write_picture(path, 1, 0, words.data(), 8));
    OA_CHECK(!oa::kingdoms::present::output::write_picture(path, 1, 1, nullptr, 4));
    OA_CHECK(!std::filesystem::exists(path));
    OA_CHECK(!oa::kingdoms::present::output::write_picture(
        std::filesystem::temp_directory_path() / "no-such-folder-here" / "x.ppm",
        1,
        1,
        words.data(),
        4
    ));
}

} // namespace

int main() {
    the_expansion_matches_the_rows();
    the_window_colour_repeats_the_top_bits();
    the_picture_is_clipped_to_the_frame();
    the_snapshot_is_the_window_colour();
    return oa::test::check_exit_status();
}
