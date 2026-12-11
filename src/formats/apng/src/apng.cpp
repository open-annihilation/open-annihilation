// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// APNG writer: the changed rectangle of each frame, its deflated rows, and
// the file's chunks in the order the APNG specification sets.

#include "oa/formats/apng.hpp"

#include <zlib.h>

#include <cstring>
#include <limits>
#include <utility>

namespace oa::formats::apng {
namespace {

constexpr uint8_t k_signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
constexpr std::size_t k_chunk_overhead = 12; // length, type and CRC
// A chunk's data length is at most 2^31 - 1.
constexpr std::size_t k_max_chunk_bytes = 0x7fffffff;
// Deflated image data per IDAT or fdAT chunk.
constexpr std::size_t k_data_chunk_bytes = 0x100000;
// Bytes handed to one zlib call, which takes a 32-bit length.
constexpr std::size_t k_zlib_piece_bytes = 0x40000000;

// IHDR: 8-bit palette indices, deflate, adaptive filtering, no interlace.
constexpr uint8_t k_bit_depth = 8;
constexpr uint8_t k_colour_type_palette = 3;
constexpr uint8_t k_compression_deflate = 0;
constexpr uint8_t k_filter_method_adaptive = 0;
constexpr uint8_t k_interlace_none = 0;
constexpr uint8_t k_filter_none = 0;
constexpr std::size_t k_ihdr_bytes = 13;
constexpr std::size_t k_actl_bytes = 8;
constexpr std::size_t k_fctl_bytes = 26;
constexpr std::size_t k_sequence_bytes = 4;

// fcTL's dispose and blend operations.
constexpr uint8_t k_dispose_none = 0;
constexpr uint8_t k_blend_source = 0;
constexpr uint8_t k_blend_over = 1;

constexpr uint8_t k_alpha_opaque = 0xff;
constexpr uint8_t k_alpha_clear = 0;

/// Appends a 32-bit value big-endian.
///
/// @param[in,out] out the bytes
/// @param value the value
void append_be32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value >> 24));
    out.push_back(static_cast<uint8_t>(value >> 16));
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value));
}

/// Appends a 16-bit value big-endian.
///
/// @param[in,out] out the bytes
/// @param value the value
void append_be16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value));
}

/// Returns the CRC of a run of bytes, carried on from an earlier one.
///
/// @param crc the CRC so far
/// @param data the bytes
/// @param size how many
/// @return the CRC with the bytes added
uint32_t crc_update(uint32_t crc, const uint8_t* data, std::size_t size) {
    uLong value = crc;
    while (size > 0) {
        const auto piece = static_cast<uInt>(size > k_zlib_piece_bytes ? k_zlib_piece_bytes : size);
        value = crc32(value, data, piece);
        data += piece;
        size -= piece;
    }
    return static_cast<uint32_t>(value);
}

/// Appends one chunk: its length, type, data and the CRC of type and data.
///
/// @param[in,out] out the file
/// @param type the four type letters
/// @param head bytes that open the data, such as a sequence number; may be empty
/// @param data the rest of the data
void append_chunk(
    std::vector<uint8_t>& out,
    const char* type,
    std::span<const uint8_t> head,
    std::span<const uint8_t> data
) {
    const std::size_t size = head.size() + data.size();
    append_be32(out, static_cast<uint32_t>(size));
    const std::size_t type_at = out.size();
    const auto* letters = reinterpret_cast<const uint8_t*>(type);
    out.insert(out.end(), letters, letters + 4);
    out.insert(out.end(), head.begin(), head.end());
    out.insert(out.end(), data.begin(), data.end());
    const uint32_t start = static_cast<uint32_t>(crc32(0L, Z_NULL, 0));
    append_be32(out, crc_update(start, out.data() + type_at, 4 + size));
}

/// Deflates bytes with zlib at its tightest.
///
/// @param input the bytes, fewer than k_zlib_piece_bytes (a frame of
///        max_side by max_side pixels and its filter bytes is)
/// @param[out] out the zlib stream
/// @return false when zlib failed or the input is too long
bool deflate_all(std::span<const uint8_t> input, std::vector<uint8_t>& out) {
    if (input.size() >= k_zlib_piece_bytes)
        return false;
    z_stream stream{};
    if (deflateInit(&stream, Z_BEST_COMPRESSION) != Z_OK)
        return false;
    out.resize(deflateBound(&stream, static_cast<uLong>(input.size())));
    stream.next_in = const_cast<Bytef*>(input.data());
    stream.avail_in = static_cast<uInt>(input.size());
    stream.next_out = out.data();
    stream.avail_out = static_cast<uInt>(out.size());
    const int status = deflate(&stream, Z_FINISH);
    const auto written = static_cast<std::size_t>(stream.total_out);
    deflateEnd(&stream);
    if (status != Z_STREAM_END)
        return false;
    out.resize(written);
    return true;
}

} // namespace

const char* refusal_text(Refusal refusal) noexcept {
    switch (refusal) {
    case Refusal::none:
        return "nothing was refused";
    case Refusal::not_started:
        return "no movie was started";
    case Refusal::bad_header:
        return "the movie's size, palette, kept index or delay unit is out of range";
    case Refusal::bad_frame:
        return "the frame's pixels do not fill the movie or index past its palette";
    case Refusal::kept_in_frame:
        return "a pixel holds the kept index";
    case Refusal::bad_delay:
        return "a frame's delay is zero";
    case Refusal::deflate:
        return "a frame could not be deflated";
    case Refusal::too_large:
        return "the movie is too large for one file";
    }
    return "the input was refused";
}

bool Writer::start(const MovieHeader& header) {
    started_ = false;
    frames_.clear();
    stored_bytes_ = 0;
    previous_.clear();
    const bool sized = header.width >= 1 && header.width <= max_side && header.height >= 1 &&
                       header.height <= max_side;
    const bool palette = !header.palette.empty() && header.palette.size() <= max_palette_entries;
    const bool kept = !header.kept_index || *header.kept_index < header.palette.size();
    if (!sized || !palette || !kept || header.delay_units_per_second == 0) {
        refusal_ = Refusal::bad_header;
        return false;
    }
    width_ = header.width;
    height_ = header.height;
    palette_.assign(header.palette.begin(), header.palette.end());
    kept_index_ = header.kept_index;
    delay_units_ = header.delay_units_per_second;
    plays_ = header.plays;
    started_ = true;
    refusal_ = Refusal::none;
    return true;
}

bool Writer::store(
    std::span<const uint8_t> pixels,
    uint32_t x,
    uint32_t y,
    uint32_t width,
    uint32_t height,
    uint16_t delay
) {
    // Each row opens with its filter byte. A pixel of the rectangle that is
    // the same in the frame before becomes the kept index, when there is one.
    const bool over = !frames_.empty() && kept_index_.has_value();
    scratch_.resize((static_cast<std::size_t>(width) + 1) * height);
    uint8_t* row = scratch_.data();
    for (uint32_t line = 0; line < height; ++line) {
        *row++ = k_filter_none;
        const std::size_t at = static_cast<std::size_t>(y + line) * width_ + x;
        const uint8_t* now = pixels.data() + at;
        if (over) {
            const uint8_t* before = previous_.data() + at;
            for (uint32_t column = 0; column < width; ++column)
                row[column] = now[column] == before[column] ? *kept_index_ : now[column];
        } else {
            std::memcpy(row, now, width);
        }
        row += width;
    }
    StoredFrame frame;
    frame.x = x;
    frame.y = y;
    frame.width = width;
    frame.height = height;
    frame.delay = delay;
    frame.over = over;
    if (!deflate_all(scratch_, frame.deflated)) {
        refusal_ = Refusal::deflate;
        return false;
    }
    stored_bytes_ += frame.deflated.size();
    frames_.push_back(std::move(frame));
    return true;
}

bool Writer::add_frame(std::span<const uint8_t> pixels, uint16_t delay) {
    if (!started_) {
        refusal_ = Refusal::not_started;
        return false;
    }
    if (delay == 0) {
        refusal_ = Refusal::bad_delay;
        return false;
    }
    const std::size_t count = static_cast<std::size_t>(width_) * height_;
    if (pixels.size() != count) {
        refusal_ = Refusal::bad_frame;
        return false;
    }
    const std::size_t entries = palette_.size();
    for (const uint8_t pixel : pixels) {
        if (pixel >= entries) {
            refusal_ = Refusal::bad_frame;
            return false;
        }
        if (kept_index_ && pixel == *kept_index_) {
            refusal_ = Refusal::kept_in_frame;
            return false;
        }
    }
    if (frames_.empty()) {
        if (!store(pixels, 0, 0, width_, height_, delay))
            return false;
        previous_.assign(pixels.begin(), pixels.end());
        refusal_ = Refusal::none;
        return true;
    }
    // The rectangle that holds every changed pixel.
    uint32_t left = width_;
    uint32_t top = height_;
    uint32_t right = 0;
    uint32_t bottom = 0;
    bool changed = false;
    for (uint32_t y = 0; y < height_; ++y) {
        const std::size_t at = static_cast<std::size_t>(y) * width_;
        const uint8_t* now = pixels.data() + at;
        const uint8_t* before = previous_.data() + at;
        if (std::memcmp(now, before, width_) == 0)
            continue;
        uint32_t first = 0;
        while (now[first] == before[first])
            ++first;
        uint32_t last = width_ - 1;
        while (now[last] == before[last])
            --last;
        changed = true;
        left = first < left ? first : left;
        right = last > right ? last : right;
        top = y < top ? y : top;
        bottom = y;
    }
    if (!changed) {
        StoredFrame& last = frames_.back();
        if (static_cast<uint32_t>(last.delay) + delay <= max_frame_delay) {
            last.delay = static_cast<uint16_t>(last.delay + delay);
            refusal_ = Refusal::none;
            return true;
        }
        left = 0;
        top = 0;
        right = 0;
        bottom = 0;
    }
    if (!store(pixels, left, top, right - left + 1, bottom - top + 1, delay))
        return false;
    previous_.assign(pixels.begin(), pixels.end());
    refusal_ = Refusal::none;
    return true;
}

bool Writer::hold_last(uint16_t delay) {
    if (!started_ || frames_.empty()) {
        refusal_ = Refusal::not_started;
        return false;
    }
    if (delay == 0) {
        refusal_ = Refusal::bad_delay;
        return false;
    }
    frames_.back().delay = delay;
    refusal_ = Refusal::none;
    return true;
}

uint32_t Writer::frame_count() const noexcept {
    return static_cast<uint32_t>(frames_.size());
}

std::size_t Writer::stored_bytes() const noexcept {
    return stored_bytes_;
}

bool Writer::finish(std::vector<uint8_t>& out) {
    if (!started_ || frames_.empty()) {
        refusal_ = Refusal::not_started;
        return false;
    }
    // Every frame's control chunk, its data chunks with their sequence
    // numbers, and the chunks around them.
    std::size_t total = sizeof k_signature + k_chunk_overhead * 4 + k_ihdr_bytes +
                        palette_.size() * 3 + max_palette_entries + k_actl_bytes;
    for (const StoredFrame& frame : frames_) {
        const std::size_t pieces = frame.deflated.size() / k_data_chunk_bytes + 1;
        const std::size_t room = std::numeric_limits<std::size_t>::max() - total;
        const std::size_t needs = k_chunk_overhead + k_fctl_bytes +
                                  pieces * (k_chunk_overhead + k_sequence_bytes) +
                                  frame.deflated.size();
        if (needs > room) {
            refusal_ = Refusal::too_large;
            return false;
        }
        total += needs;
    }
    if (frames_.size() > k_max_chunk_bytes / 2) {
        refusal_ = Refusal::too_large;
        return false;
    }

    std::vector<uint8_t> file;
    file.reserve(total);
    file.insert(file.end(), k_signature, k_signature + sizeof k_signature);
    std::vector<uint8_t> body;
    append_be32(body, width_);
    append_be32(body, height_);
    body.push_back(k_bit_depth);
    body.push_back(k_colour_type_palette);
    body.push_back(k_compression_deflate);
    body.push_back(k_filter_method_adaptive);
    body.push_back(k_interlace_none);
    append_chunk(file, "IHDR", {}, body);

    body.clear();
    for (const Rgb& entry : palette_) {
        body.push_back(entry.r);
        body.push_back(entry.g);
        body.push_back(entry.b);
    }
    append_chunk(file, "PLTE", {}, body);
    if (kept_index_) {
        // Alpha for the entries up to the kept one; the entries after it are
        // opaque without being listed.
        body.assign(static_cast<std::size_t>(*kept_index_) + 1, k_alpha_opaque);
        body.back() = k_alpha_clear;
        append_chunk(file, "tRNS", {}, body);
    }

    body.clear();
    append_be32(body, static_cast<uint32_t>(frames_.size()));
    append_be32(body, plays_);
    append_chunk(file, "acTL", {}, body);

    uint32_t sequence = 0;
    for (std::size_t index = 0; index < frames_.size(); ++index) {
        const StoredFrame& frame = frames_[index];
        body.clear();
        append_be32(body, sequence++);
        append_be32(body, frame.width);
        append_be32(body, frame.height);
        append_be32(body, frame.x);
        append_be32(body, frame.y);
        append_be16(body, frame.delay);
        append_be16(body, delay_units_);
        body.push_back(k_dispose_none);
        body.push_back(frame.over ? k_blend_over : k_blend_source);
        append_chunk(file, "fcTL", {}, body);
        const std::span<const uint8_t> data(frame.deflated);
        for (std::size_t at = 0; at < data.size(); at += k_data_chunk_bytes) {
            const std::size_t size =
                data.size() - at < k_data_chunk_bytes ? data.size() - at : k_data_chunk_bytes;
            if (index == 0) {
                append_chunk(file, "IDAT", {}, data.subspan(at, size));
                continue;
            }
            uint8_t head[k_sequence_bytes] = {
                static_cast<uint8_t>(sequence >> 24),
                static_cast<uint8_t>(sequence >> 16),
                static_cast<uint8_t>(sequence >> 8),
                static_cast<uint8_t>(sequence),
            };
            ++sequence;
            append_chunk(file, "fdAT", head, data.subspan(at, size));
        }
    }
    append_chunk(file, "IEND", {}, {});
    out = std::move(file);
    refusal_ = Refusal::none;
    return true;
}

} // namespace oa::formats::apng
