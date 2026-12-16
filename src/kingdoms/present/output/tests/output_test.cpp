// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms frame's samples: the game's own expansions for a picture file
// of the frame and for a 5-6-5 display, the colour the window shows, a picture drawn
// into a frame, and the pictures a snapshot writes.

#include "oa/kingdoms/present/output.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

// Reference cases, generated: set syjsrzxjjk, 2 cases. Do not edit by hand.
enum ConvertRowsBuffer : int8_t {
    convert_rows_backend,
    convert_rows_locked,
    convert_rows_samples,
    convert_rows_dest
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConvertRowsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConvertRowsCase {
    const char* name{};
    ConvertRowsRef backend_ref{};
    ConvertRowsRef locked_ref{};
    int32_t backend_width{};
    ConvertRowsRef backend_frame{};
    int32_t locked_height{};
    int32_t locked_pitch{};
    ConvertRowsRef locked_surface{};
    bool paired_written{};
    uint8_t paired_after{};
    /// Index into convert_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ConvertRowsCase convert_rows_cases[] = {
    {"one row of four",
     {convert_rows_backend, 0},
     {convert_rows_locked, 0},
     4,
     {convert_rows_samples, 0},
     1,
     8,
     {convert_rows_dest, 0},
     false,
     0,
     0,
     8},
    {"two rows paired",
     {convert_rows_backend, 0},
     {convert_rows_locked, 0},
     4,
     {convert_rows_samples, 0},
     2,
     8,
     {convert_rows_dest, 0},
     false,
     0,
     8,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConvertRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ConvertRowsChange convert_rows_changes[] = {
    {convert_rows_dest, 0, 0x1f},  {convert_rows_dest, 1, 0x00},  {convert_rows_dest, 2, 0xc0},
    {convert_rows_dest, 3, 0x07},  {convert_rows_dest, 4, 0x00},  {convert_rows_dest, 5, 0xf0},
    {convert_rows_dest, 6, 0xdf},  {convert_rows_dest, 7, 0xff},  {convert_rows_dest, 0, 0x1f},
    {convert_rows_dest, 1, 0x00},  {convert_rows_dest, 2, 0xc0},  {convert_rows_dest, 3, 0x07},
    {convert_rows_dest, 4, 0x00},  {convert_rows_dest, 5, 0xf0},  {convert_rows_dest, 6, 0xdf},
    {convert_rows_dest, 7, 0xff},  {convert_rows_dest, 8, 0x1f},  {convert_rows_dest, 9, 0x00},
    {convert_rows_dest, 10, 0xc0}, {convert_rows_dest, 11, 0x07}, {convert_rows_dest, 12, 0x00},
    {convert_rows_dest, 13, 0x10}, {convert_rows_dest, 14, 0xdf}, {convert_rows_dest, 15, 0xff},
};
// End of reference cases syjsrzxjjk.

// Reference cases, generated: set hhyphvmtkh, 1 case. Do not edit by hand.
enum WritePictureBuffer : int8_t {
    write_picture_backend,
    write_picture_path,
    write_picture_samples,
    write_picture_file,
    write_picture_row
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WritePictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WritePictureCase {
    const char* name{};
    WritePictureRef backend_ref{};
    WritePictureRef path_ref{};
    int32_t backend_width{};
    int32_t backend_height{};
    WritePictureRef backend_frame{};
    uint32_t result{};
    /// Index into write_picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into write_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WritePictureCase write_picture_cases[] = {
    {"two by two",
     {write_picture_backend, 0},
     {write_picture_path, 0},
     2,
     2,
     {write_picture_samples, 0},
     1u,
     0,
     2,
     0,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WritePictureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WritePictureChange write_picture_changes[] = {
    {write_picture_row, 0, 0xf8},
    {write_picture_row, 4, 0xf8},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WritePictureCall {
    WritePictureCalled called{};
    uint8_t argument_count{};
    WritePictureRef arguments[4]{};
    WritePictureRef result{};
};

inline constexpr WritePictureCall write_picture_calls[] = {
    {write_picture_calls_open_file, 2, {{write_picture_path, 0}, {-3, 0}}, {write_picture_file, 0}},
    {write_picture_calls_write_file,
     4,
     {{-2, 0}, {-1, 14}, {-1, 1}, {write_picture_file, 0}},
     {-1, 1}},
    {write_picture_calls_write_file,
     4,
     {{-2, 0}, {-1, 40}, {-1, 1}, {write_picture_file, 0}},
     {-1, 1}},
    {write_picture_calls_file_pos, 1, {{write_picture_file, 0}}, {-1, 54}},
    {write_picture_calls_allocate, 1, {{-1, 6}}, {write_picture_row, 0}},
    {write_picture_calls_write_file,
     4,
     {{write_picture_row, 0}, {-1, 3}, {-1, 2}, {write_picture_file, 0}},
     {-1, 1}},
    {write_picture_calls_write_file,
     4,
     {{write_picture_row, 0}, {-1, 3}, {-1, 2}, {write_picture_file, 0}},
     {-1, 1}},
    {write_picture_calls_file_pos, 1, {{write_picture_file, 0}}, {-1, 66}},
    {write_picture_calls_seek_file, 3, {{write_picture_file, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {write_picture_calls_write_file,
     4,
     {{-2, 0}, {-1, 14}, {-1, 1}, {write_picture_file, 0}},
     {-1, 1}},
    {write_picture_calls_release, 1, {{write_picture_row, 0}}, {-1, 0}},
    {write_picture_calls_close_file, 1, {{write_picture_file, 0}}, {-1, 0}},
};
// End of reference cases hhyphvmtkh.

namespace {

using oa::kingdoms::present::output::Channels;
using oa::kingdoms::present::surface::Frame;

constexpr uint16_t kRowSamples[2][4] = {
    {0x001f, 0x03e0, 0xf800, 0x7fff},
    {0x801f, 0x83e0, 0x8800, 0x7fff},
};

// Picture-file rows, bottom row first, blue then green then red.
constexpr uint8_t kPictureBottom[6] = {0xf8, 0xf8, 0xf8, 0x00, 0x00, 0xf0};
constexpr uint8_t kPictureTop[6] = {0xf8, 0x00, 0x00, 0x00, 0xf8, 0x00};
constexpr uint16_t kPictureSamples[4] = {0x001f, 0x03e0, 0x7fff, 0xf800};

void expect_channels(const Channels& colour, uint8_t blue, uint8_t green, uint8_t red) {
    OA_CHECK(colour.blue == blue);
    OA_CHECK(colour.green == green);
    OA_CHECK(colour.red == red);
}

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
            const uint16_t word =
                oa::kingdoms::present::output::sample_as_rgb565(samples[case_index][pixel]);
            const ConvertRowsChange& low = convert_rows_changes[recorded.first_change + pixel * 2];
            const ConvertRowsChange& high =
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
            OA_CHECK(static_cast<uint8_t>(word) == low.value);
            OA_CHECK(static_cast<uint8_t>(word >> 8) == high.value);
        }
    }
    const Channels marked = oa::kingdoms::present::output::expand_sample(0x801f);
    const Channels plain = oa::kingdoms::present::output::expand_sample(0x001f);
    OA_CHECK(marked.red == plain.red && marked.green == plain.green && marked.blue == plain.blue);

    const WritePictureCase& picture = write_picture_cases[0];
    OA_CHECK(picture.result == 1u);
    OA_CHECK(picture.call_count == 12);
    OA_CHECK(picture.change_count == 2);
    OA_CHECK(write_picture_calls[picture.first_call + 5].called == write_picture_calls_write_file);
    OA_CHECK(write_picture_calls[picture.first_call + 6].called == write_picture_calls_write_file);
    const Channels top_left = oa::kingdoms::present::output::expand_sample(kPictureSamples[0]);
    const Channels top_right = oa::kingdoms::present::output::expand_sample(kPictureSamples[1]);
    OA_CHECK(top_left.blue == write_picture_changes[picture.first_change].value);
    OA_CHECK(write_picture_changes[picture.first_change].offset == 0);
    OA_CHECK(top_right.green == write_picture_changes[picture.first_change + 1].value);
    OA_CHECK(write_picture_changes[picture.first_change + 1].offset == 4);
    expect_channels(top_left, kPictureTop[0], kPictureTop[1], kPictureTop[2]);
    expect_channels(top_right, kPictureTop[3], kPictureTop[4], kPictureTop[5]);
    expect_channels(
        oa::kingdoms::present::output::expand_sample(kPictureSamples[2]),
        kPictureBottom[0],
        kPictureBottom[1],
        kPictureBottom[2]
    );
    expect_channels(
        oa::kingdoms::present::output::expand_sample(kPictureSamples[3]),
        kPictureBottom[3],
        kPictureBottom[4],
        kPictureBottom[5]
    );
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

uint32_t word_at(const std::vector<uint8_t>& bytes, std::size_t at) {
    uint32_t word = 0;
    std::memcpy(&word, bytes.data() + at, 4);
    return word;
}

void the_window_rows_are_the_rectangle() {
    const Frame frame = numbered(5, 4, 7);
    std::vector<uint8_t> xrgb(3 * 20, 0x5a);
    oa::kingdoms::present::output::convert_xrgb(frame, 1, 2, 3, 2, xrgb.data(), 20);
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 3; ++column) {
            const uint16_t sample = frame.pixels()[(2 + row) * 7 + 1 + column];
            OA_CHECK(
                word_at(xrgb, static_cast<std::size_t>(row * 20 + column * 4)) ==
                oa::kingdoms::present::output::display_colour(sample)
            );
        }
        // The pitch's slack is left alone.
        for (int slack = 12; slack < 20; ++slack)
            OA_CHECK(xrgb[static_cast<std::size_t>(row * 20 + slack)] == 0x5a);
    }
    OA_CHECK(xrgb[40] == 0x5a);

    std::vector<uint8_t> rgb565(3 * 10, 0x5a);
    oa::kingdoms::present::output::convert_rgb565(frame, 3, 0, 2, 2, rgb565.data(), 10);
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 2; ++column) {
            uint16_t got = 0;
            std::memcpy(&got, rgb565.data() + row * 10 + column * 2, 2);
            OA_CHECK(
                got == oa::kingdoms::present::output::sample_as_rgb565(
                           frame.pixels()[row * 7 + 3 + column]
                       )
            );
        }
        OA_CHECK(rgb565[static_cast<std::size_t>(row * 10 + 4)] == 0x5a);
    }
    // The row after the rectangle is left alone.
    for (std::size_t at = 20; at < 30; ++at)
        OA_CHECK(rgb565[at] == 0x5a);

    // A rectangle that leaves the frame, or is empty, converts nothing.
    std::vector<uint8_t> untouched(64, 0x5a);
    oa::kingdoms::present::output::convert_xrgb(frame, 3, 0, 3, 1, untouched.data(), 16);
    oa::kingdoms::present::output::convert_xrgb(frame, 0, 3, 1, 2, untouched.data(), 16);
    oa::kingdoms::present::output::convert_xrgb(frame, -1, 0, 1, 1, untouched.data(), 16);
    oa::kingdoms::present::output::convert_xrgb(frame, 0, 0, 0, 1, untouched.data(), 16);
    oa::kingdoms::present::output::convert_rgb565(frame, 4, 3, 2, 1, untouched.data(), 16);
    for (const uint8_t byte : untouched)
        OA_CHECK(byte == 0x5a);
    // The last column and row are inside.
    oa::kingdoms::present::output::convert_xrgb(frame, 4, 3, 1, 1, untouched.data(), 16);
    OA_CHECK(
        word_at(untouched, 0) ==
        oa::kingdoms::present::output::display_colour(frame.pixels()[3 * 7 + 4])
    );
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
    Frame frame(2, 2);
    frame.pixels()[0] = 0x7c00;
    frame.pixels()[1] = 0x83e0;
    frame.pixels()[2] = 0x001f;
    frame.pixels()[3] = 0x4210;
    const std::filesystem::path path = scratch_file("oa-kingdoms-output-snapshot");
    OA_CHECK(oa::kingdoms::present::output::write_snapshot(path, frame));
    const std::string expected =
        std::string("P6\n2 2\n255\n") +
        std::string("\xff\x00\x00\x00\xff\x00\x00\x00\xff\x84\x84\x84", 12);
    OA_CHECK(read_file(path) == expected);
    std::filesystem::remove(path);

    const Frame empty(0, 0);
    OA_CHECK(!oa::kingdoms::present::output::write_snapshot(path, empty));
    OA_CHECK(!std::filesystem::exists(path));
    const std::vector<uint8_t> words(16, 0);
    OA_CHECK(!oa::kingdoms::present::output::write_picture(path, 0, 1, words.data(), 16));
    OA_CHECK(!oa::kingdoms::present::output::write_picture(path, 1, 0, words.data(), 16));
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
    the_window_rows_are_the_rectangle();
    the_picture_is_clipped_to_the_frame();
    the_snapshot_is_the_window_colour();
    return oa::test::check_exit_status();
}
