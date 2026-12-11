// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The APNG writer: the file's chunks in order with their checksums and
// sequence numbers, every frame played back through zlib to the pictures
// it was given, the first frame read by the engine's PNG reader, the
// changed rectangle, the kept index, merged frames and the refusals.
//
// With --write DIR the test also leaves its movies in DIR, for
// tools/check_apng_decoders.py to play through other decoders.

#include "oa/formats/apng.hpp"
#include "oa/formats/png.hpp"
#include "oa/test/check.hpp"

#include <zlib.h>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace apng = oa::formats::apng;
namespace png = oa::formats::png;

/// One chunk of a file: its type and data.
struct Chunk {
    std::string type;
    std::vector<uint8_t> data;
};

/// Reads a big-endian 32-bit value.
///
/// @param bytes the first of four bytes
/// @return the value
uint32_t be32(const uint8_t* bytes) {
    return (uint32_t{bytes[0]} << 24) | (uint32_t{bytes[1]} << 16) | (uint32_t{bytes[2]} << 8) |
           uint32_t{bytes[3]};
}

/// Reads a big-endian 16-bit value.
///
/// @param bytes the first of two bytes
/// @return the value
uint16_t be16(const uint8_t* bytes) {
    return static_cast<uint16_t>((bytes[0] << 8) | bytes[1]);
}

/// Splits a PNG file into chunks, checking the signature and each CRC.
///
/// @param file the file
/// @param[out] chunks the chunks in file order
/// @return false when the signature, a length or a CRC is wrong
bool split_chunks(std::span<const uint8_t> file, std::vector<Chunk>& chunks) {
    if (!png::has_signature(file))
        return false;
    std::size_t at = png::k_signature_bytes;
    while (at < file.size()) {
        if (file.size() - at < 12)
            return false;
        const uint32_t length = be32(file.data() + at);
        if (file.size() - at - 12 < length)
            return false;
        const uint8_t* type = file.data() + at + 4;
        const uint32_t crc = static_cast<uint32_t>(crc32(crc32(0L, Z_NULL, 0), type, length + 4));
        if (crc != be32(type + 4 + length))
            return false;
        Chunk chunk;
        chunk.type.assign(reinterpret_cast<const char*>(type), 4);
        chunk.data.assign(type + 4, type + 4 + length);
        chunks.push_back(std::move(chunk));
        at += 12 + length;
    }
    return at == file.size();
}

/// Inflates a zlib stream.
///
/// @param data the stream
/// @param size the bytes it inflates to
/// @param[out] out the inflated bytes
/// @return false when the stream is not a whole zlib stream of that size
bool inflate_exact(const std::vector<uint8_t>& data, std::size_t size, std::vector<uint8_t>& out) {
    out.assign(size, 0);
    uLongf written = static_cast<uLongf>(size);
    if (uncompress(out.data(), &written, data.data(), static_cast<uLong>(data.size())) != Z_OK)
        return false;
    return written == size;
}

/// What one frame control chunk holds.
struct Control {
    uint32_t sequence{};
    uint32_t width{};
    uint32_t height{};
    uint32_t x{};
    uint32_t y{};
    uint16_t delay{};
    uint16_t units{};
    uint8_t dispose{};
    uint8_t blend{};
};

/// A file played back: its frames as the canvas shows them after each.
struct Played {
    uint32_t width{};
    uint32_t height{};
    uint32_t frame_count{};
    uint32_t plays{};
    std::vector<uint8_t> palette;
    std::vector<uint8_t> alpha;
    std::vector<Control> controls;
    std::vector<std::vector<uint8_t>> canvases;
};

/// Plays an APNG file as a decoder does, holding the canvas as palette
/// indices: a pixel whose index is transparent keeps what was under it.
///
/// @param file the file
/// @param[out] played what the file holds and shows
/// @return false when its chunks or sequence numbers are out of order
bool play(std::span<const uint8_t> file, Played& played) {
    std::vector<Chunk> chunks;
    if (!split_chunks(file, chunks) || chunks.empty() || chunks.front().type != "IHDR" ||
        chunks.back().type != "IEND")
        return false;
    const std::vector<uint8_t>& header = chunks.front().data;
    if (header.size() != 13 || header[8] != 8 || header[9] != 3 || header[12] != 0)
        return false;
    played.width = be32(header.data());
    played.height = be32(header.data() + 4);
    std::vector<uint8_t> canvas(static_cast<std::size_t>(played.width) * played.height, 0);
    uint32_t expected_sequence = 0;
    bool seen_actl = false;
    bool seen_idat = false;
    std::vector<uint8_t> pending;
    Control control;
    bool open = false;
    const auto close_frame = [&]() {
        if (!open)
            return true;
        std::vector<uint8_t> rows;
        const std::size_t row = static_cast<std::size_t>(control.width) + 1;
        if (!inflate_exact(pending, row * control.height, rows))
            return false;
        for (uint32_t y = 0; y < control.height; ++y) {
            if (rows[y * row] != 0)
                return false;
            for (uint32_t x = 0; x < control.width; ++x) {
                const uint8_t index = rows[y * row + 1 + x];
                const bool clear = index < played.alpha.size() && played.alpha[index] == 0;
                if (control.blend == 1 && clear)
                    continue;
                canvas[static_cast<std::size_t>(control.y + y) * played.width + control.x + x] =
                    index;
            }
        }
        played.canvases.push_back(canvas);
        pending.clear();
        open = false;
        return true;
    };
    for (std::size_t index = 1; index + 1 < chunks.size(); ++index) {
        const Chunk& chunk = chunks[index];
        if (chunk.type == "PLTE") {
            played.palette = chunk.data;
        } else if (chunk.type == "tRNS") {
            played.alpha = chunk.data;
        } else if (chunk.type == "acTL") {
            if (chunk.data.size() != 8 || seen_idat)
                return false;
            seen_actl = true;
            played.frame_count = be32(chunk.data.data());
            played.plays = be32(chunk.data.data() + 4);
        } else if (chunk.type == "fcTL") {
            if (!close_frame() || chunk.data.size() != 26)
                return false;
            const uint8_t* body = chunk.data.data();
            control.sequence = be32(body);
            control.width = be32(body + 4);
            control.height = be32(body + 8);
            control.x = be32(body + 12);
            control.y = be32(body + 16);
            control.delay = be16(body + 20);
            control.units = be16(body + 22);
            control.dispose = body[24];
            control.blend = body[25];
            if (control.sequence != expected_sequence++ ||
                control.x + control.width > played.width ||
                control.y + control.height > played.height)
                return false;
            played.controls.push_back(control);
            open = true;
        } else if (chunk.type == "IDAT") {
            if (!seen_actl || played.controls.size() != 1)
                return false;
            seen_idat = true;
            pending.insert(pending.end(), chunk.data.begin(), chunk.data.end());
        } else if (chunk.type == "fdAT") {
            if (chunk.data.size() < 4 || be32(chunk.data.data()) != expected_sequence++)
                return false;
            pending.insert(pending.end(), chunk.data.begin() + 4, chunk.data.end());
        } else {
            return false;
        }
    }
    return close_frame() && seen_idat && played.frame_count == played.controls.size();
}

/// A small palette: black, red, green, blue, white and a transparent marker.
std::vector<apng::Rgb> test_palette() {
    return {{0, 0, 0}, {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}, {255, 0, 255}};
}

constexpr uint8_t k_black = 0;
constexpr uint8_t k_red = 1;
constexpr uint8_t k_green = 2;
constexpr uint8_t k_white = 4;
constexpr uint8_t k_marker = 5;

/// A picture of width by height pixels with a striped background and one
/// red square of side 2 at (x, y).
///
/// @param width pixels across
/// @param height pixels down
/// @param x the square's left edge
/// @param y the square's top edge
/// @return the palette indices
std::vector<uint8_t> picture_with_square(uint32_t width, uint32_t height, uint32_t x, uint32_t y) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(width) * height);
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column)
            pixels[row * width + column] = (row / 2) % 2 == 0 ? k_black : k_green;
    for (uint32_t row = y; row < y + 2 && row < height; ++row)
        for (uint32_t column = x; column < x + 2 && column < width; ++column)
            pixels[row * width + column] = k_red;
    return pixels;
}

std::filesystem::path g_write_folder;

/// Leaves a movie in the --write folder, when one was named.
///
/// @param name the file's name
/// @param file the movie
void leave(std::string_view name, const std::vector<uint8_t>& file) {
    if (g_write_folder.empty())
        return;
    std::ofstream out(g_write_folder / std::string(name), std::ios::binary | std::ios::trunc);
    out.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    OA_CHECK(out.good());
}

// Three frames with a kept index: the square moves right, then down. Every
// frame plays back to the picture it was given, the later ones as the
// rectangle that changed, laid over the frame before.
void moving_square_plays_back() {
    const std::vector<apng::Rgb> palette = test_palette();
    apng::Writer writer;
    apng::MovieHeader header;
    header.width = 12;
    header.height = 9;
    header.palette = palette;
    header.kept_index = k_marker;
    header.delay_units_per_second = 10;
    header.plays = apng::plays_for_ever;
    OA_CHECK(writer.start(header));
    const std::vector<std::vector<uint8_t>> frames = {
        picture_with_square(12, 9, 1, 1),
        picture_with_square(12, 9, 4, 1),
        picture_with_square(12, 9, 4, 6),
    };
    for (const auto& frame : frames)
        OA_CHECK(writer.add_frame(frame, 1));
    OA_CHECK(writer.hold_last(20));
    OA_CHECK(writer.frame_count() == 3);
    std::vector<uint8_t> file;
    OA_CHECK(writer.finish(file));
    leave("moving-square.png", file);

    Played played;
    OA_CHECK(play(file, played));
    OA_CHECK(played.width == 12 && played.height == 9);
    OA_CHECK(played.frame_count == 3 && played.plays == 0);
    OA_CHECK(played.palette.size() == palette.size() * 3);
    OA_CHECK(played.alpha.size() == k_marker + 1u);
    OA_CHECK(played.alpha.size() == 6 && played.alpha[k_marker] == 0 && played.alpha[k_red] == 255);
    OA_CHECK(played.canvases.size() == 3);
    for (std::size_t index = 0; index < frames.size() && index < played.canvases.size(); ++index)
        OA_CHECK(played.canvases[index] == frames[index]);
    if (played.controls.size() == 3) {
        const Control& first = played.controls[0];
        OA_CHECK(first.x == 0 && first.y == 0 && first.width == 12 && first.height == 9);
        OA_CHECK(first.blend == 0 && first.dispose == 0 && first.delay == 1 && first.units == 10);
        // The square moved from columns 1-2 to 4-5 in rows 1-2.
        const Control& second = played.controls[1];
        OA_CHECK(second.x == 1 && second.y == 1 && second.width == 5 && second.height == 2);
        OA_CHECK(second.blend == 1);
        const Control& third = played.controls[2];
        OA_CHECK(third.x == 4 && third.y == 1 && third.width == 2 && third.height == 7);
        OA_CHECK(third.delay == 20);
    }
}

// The first frame is the file's image, which a PNG reader that knows no
// animation shows.
void first_frame_is_the_image() {
    const std::vector<apng::Rgb> palette = test_palette();
    apng::Writer writer;
    apng::MovieHeader header;
    header.width = 7;
    header.height = 5;
    header.palette = palette;
    header.kept_index = k_marker;
    header.delay_units_per_second = 30;
    OA_CHECK(writer.start(header));
    const std::vector<uint8_t> first = picture_with_square(7, 5, 2, 2);
    OA_CHECK(writer.add_frame(first, 3));
    OA_CHECK(writer.add_frame(picture_with_square(7, 5, 0, 0), 3));
    std::vector<uint8_t> file;
    OA_CHECK(writer.finish(file));
    leave("first-frame.png", file);

    png::Messages messages;
    png::Info info;
    OA_CHECK(png::read_info(file, messages, &info));
    OA_CHECK(info.header.width == 7 && info.header.height == 5);
    OA_CHECK(info.header.color_type == png::ColorType::palette && info.header.bit_depth == 8);
    OA_CHECK(info.has_palette && info.palette_entries == palette.size());
    std::vector<uint8_t> rows(png::row_bytes(info.header, {}) * info.header.height);
    OA_CHECK(png::read_image(file, info, {}, messages, rows) == png::Progress::end);
    OA_CHECK(rows == first);
}

// A frame equal to the one before lengthens it; without a kept index each
// pixel of the rectangle is stored as it is and drawn as the source.
void merges_and_plain_frames() {
    const std::vector<apng::Rgb> palette = test_palette();
    apng::Writer writer;
    apng::MovieHeader header;
    header.width = 6;
    header.height = 6;
    header.palette = palette;
    header.delay_units_per_second = 10;
    header.plays = 1;
    OA_CHECK(writer.start(header));
    const std::vector<uint8_t> still = picture_with_square(6, 6, 0, 0);
    OA_CHECK(writer.add_frame(still, 2));
    OA_CHECK(writer.add_frame(still, 3));
    OA_CHECK(writer.frame_count() == 1);
    std::vector<uint8_t> moved = still;
    moved[5 * 6 + 5] = k_white;
    OA_CHECK(writer.add_frame(moved, 1));
    OA_CHECK(writer.frame_count() == 2);
    std::vector<uint8_t> file;
    OA_CHECK(writer.finish(file));
    leave("plain.png", file);
    Played played;
    OA_CHECK(play(file, played));
    OA_CHECK(played.alpha.empty());
    OA_CHECK(played.plays == 1);
    if (played.controls.size() == 2 && played.canvases.size() == 2) {
        OA_CHECK(played.controls[0].delay == 5);
        const Control& changed = played.controls[1];
        OA_CHECK(changed.x == 5 && changed.y == 5 && changed.width == 1 && changed.height == 1);
        OA_CHECK(changed.blend == 0);
        OA_CHECK(played.canvases[0] == still && played.canvases[1] == moved);
    }

    // A still frame past the longest delay is stored as one kept pixel.
    apng::Writer held;
    header.kept_index = k_marker;
    OA_CHECK(held.start(header));
    OA_CHECK(held.add_frame(still, apng::max_frame_delay));
    OA_CHECK(held.add_frame(still, 1));
    OA_CHECK(held.frame_count() == 2);
    OA_CHECK(held.finish(file));
    Played kept;
    OA_CHECK(play(file, kept));
    if (kept.controls.size() == 2 && kept.canvases.size() == 2) {
        OA_CHECK(kept.controls[1].width == 1 && kept.controls[1].height == 1);
        OA_CHECK(kept.canvases[1] == still);
    }
}

// A large picture with a few moving marks stays small: what did not change
// deflates to almost nothing.
void moving_marks_stay_small() {
    std::vector<apng::Rgb> palette(256);
    for (std::size_t index = 0; index < palette.size(); ++index)
        palette[index] = {static_cast<uint8_t>(index), static_cast<uint8_t>(255 - index), 64};
    constexpr uint32_t side = 400;
    std::vector<uint8_t> background(static_cast<std::size_t>(side) * side);
    uint32_t state = 12345;
    for (uint8_t& pixel : background) {
        state = state * 1103515245u + 12345u;
        pixel = static_cast<uint8_t>(16 + ((state >> 16) % 64));
    }
    apng::Writer writer;
    apng::MovieHeader header;
    header.width = side;
    header.height = side;
    header.palette = palette;
    header.kept_index = 255;
    header.delay_units_per_second = 10;
    OA_CHECK(writer.start(header));
    std::vector<uint8_t> frame;
    std::size_t first_bytes = 0;
    for (uint32_t step = 0; step < 60; ++step) {
        frame = background;
        // Two marks at opposite corners, so the changed rectangle covers
        // nearly the whole picture.
        for (uint32_t mark = 0; mark < 2; ++mark) {
            const uint32_t at = mark == 0 ? 10 + step : side - 20 - step;
            for (uint32_t y = at; y < at + 3; ++y)
                for (uint32_t x = at; x < at + 3; ++x)
                    frame[y * side + x] = 200;
        }
        OA_CHECK(writer.add_frame(frame, 1));
        if (step == 0)
            first_bytes = writer.stored_bytes();
    }
    std::vector<uint8_t> file;
    OA_CHECK(writer.finish(file));
    leave("moving-marks.png", file);
    OA_CHECK(writer.frame_count() == 60);
    // Each later frame, two moving marks over a rectangle nearly the
    // picture's size, costs under a byte for every 50 of its pixels, where
    // the first costs more than half a byte a pixel.
    OA_CHECK(first_bytes > side * side / 2);
    OA_CHECK((writer.stored_bytes() - first_bytes) / 59 < side * side / 50);
    Played played;
    OA_CHECK(play(file, played));
    OA_CHECK(played.canvases.size() == 60);
    if (!played.canvases.empty())
        OA_CHECK(played.canvases.back() == frame);
}

// What the writer refuses, and that a refusal leaves the movie as it was.
void refusals() {
    const std::vector<apng::Rgb> palette = test_palette();
    apng::Writer writer;
    const std::vector<uint8_t> frame = picture_with_square(4, 4, 0, 0);
    std::vector<uint8_t> file;
    OA_CHECK(!writer.add_frame(frame, 1));
    OA_CHECK(writer.last_refusal() == apng::Refusal::not_started);
    OA_CHECK(!writer.finish(file));
    OA_CHECK(file.empty());

    apng::MovieHeader header;
    header.width = 4;
    header.height = 4;
    header.palette = palette;
    header.delay_units_per_second = 10;
    header.kept_index = 6;
    OA_CHECK(!writer.start(header));
    OA_CHECK(writer.last_refusal() == apng::Refusal::bad_header);
    header.kept_index = k_marker;
    header.width = 0;
    OA_CHECK(!writer.start(header));
    header.width = apng::max_side + 1;
    OA_CHECK(!writer.start(header));
    header.width = 4;
    header.delay_units_per_second = 0;
    OA_CHECK(!writer.start(header));
    header.delay_units_per_second = 10;
    header.palette = {};
    OA_CHECK(!writer.start(header));
    header.palette = palette;
    OA_CHECK(writer.start(header));
    OA_CHECK(!writer.finish(file));
    OA_CHECK(!writer.hold_last(5));

    OA_CHECK(!writer.add_frame(std::span<const uint8_t>(frame).first(15), 1));
    OA_CHECK(writer.last_refusal() == apng::Refusal::bad_frame);
    std::vector<uint8_t> past = frame;
    past[3] = 6;
    OA_CHECK(!writer.add_frame(past, 1));
    OA_CHECK(writer.last_refusal() == apng::Refusal::bad_frame);
    std::vector<uint8_t> marked = frame;
    marked[7] = k_marker;
    OA_CHECK(!writer.add_frame(marked, 1));
    OA_CHECK(writer.last_refusal() == apng::Refusal::kept_in_frame);
    OA_CHECK(!writer.add_frame(frame, 0));
    OA_CHECK(writer.last_refusal() == apng::Refusal::bad_delay);
    OA_CHECK(writer.frame_count() == 0);
    OA_CHECK(writer.add_frame(frame, 1));
    OA_CHECK(writer.last_refusal() == apng::Refusal::none);
    OA_CHECK(!writer.hold_last(0));
    OA_CHECK(writer.finish(file));
    Played played;
    OA_CHECK(play(file, played));
    OA_CHECK(played.frame_count == 1);
    OA_CHECK(
        std::string_view(apng::refusal_text(apng::Refusal::kept_in_frame)) ==
        "a pixel holds the kept index"
    );
}

} // namespace

int main(int argc, char** argv) {
    for (int index = 1; index + 1 < argc; ++index)
        if (std::string_view(argv[index]) == "--write")
            g_write_folder = std::filesystem::path(argv[index + 1]);
    if (!g_write_folder.empty())
        std::filesystem::create_directories(g_write_folder);
    moving_square_plays_back();
    first_frame_is_the_image();
    merges_and_plain_frames();
    moving_marks_stay_small();
    refusals();
    return oa::test::check_exit_status();
}
