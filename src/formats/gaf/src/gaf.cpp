// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/gaf.hpp"
#include "oa/base/bytes.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace oa::formats::gaf {
namespace {

// Row-command bits of compressed frames. Bit 0 is a transparent skip. Otherwise
// bit 1 selects a repeated byte; a clear pair is a literal run. Counted runs
// store length-1 in the high bits.
namespace compression {
constexpr uint8_t transparent_flag = 0x01;
constexpr uint8_t repeat_flag = 0x02;
constexpr unsigned transparent_shift = 1;
constexpr unsigned counted_shift = 2;
constexpr std::size_t counted_bias = 1;
} // namespace compression

constexpr std::size_t pointer_bytes = sizeof(uint32_t);
constexpr std::size_t row_length_bytes = sizeof(uint16_t);
/// Bytes a decoded palette index takes: the index and its coverage byte.
constexpr std::size_t decoded_bytes_per_pixel = 2;
/// Bytes a decoded 16-bit sample takes: the two sample bytes and coverage.
constexpr std::size_t decoded_bytes_per_sample = 3;

/// The sample layout `game` reads from `format_byte`.
///
/// Total Annihilation reads byte 0 as raw indices and every other byte as
/// row commands. Kingdoms reads byte 0 as raw indices, byte 2 as alternating
/// runs, and bytes 4 and 5 as 16-bit samples. Every other Kingdoms byte is
/// row commands, which is how its 8-bit drawer draws a byte it does not
/// treat on its own.
[[nodiscard]] PixelFormat layout_of(uint8_t format_byte, Game game) noexcept {
    if (game == Game::totala)
        return format_byte == 0 ? PixelFormat::index8 : PixelFormat::index8_rows;
    switch (format_byte) {
    case 0:
        return PixelFormat::index8;
    case 2:
        return PixelFormat::index8_runs;
    case 4:
        return PixelFormat::argb4444;
    case 5:
        return PixelFormat::argb1555;
    default:
        return PixelFormat::index8_rows;
    }
}

[[nodiscard]] bool truecolour(PixelFormat format) noexcept {
    return format == PixelFormat::argb4444 || format == PixelFormat::argb1555;
}

[[nodiscard]] bool compressed_indices(PixelFormat format) noexcept {
    return format == PixelFormat::index8_rows || format == PixelFormat::index8_runs;
}

/// Sets the coverage of 16-bit samples: a sample is drawn when its alpha
/// is nonzero.
///
/// @param samples `count` little-endian samples
/// @param[out] coverage `count` bytes, 1 for a drawn sample
/// @param count samples
/// @param format argb4444 or argb1555
void cover_truecolour(
    const uint8_t* samples, uint8_t* coverage, std::size_t count, PixelFormat format
) noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        const auto sample = base::bytes::load_le16(samples + index * 2);
        const bool drawn =
            format == PixelFormat::argb1555 ? (sample & 0x8000U) != 0 : (sample >> 12U) != 0;
        coverage[index] = drawn ? 1U : 0U;
    }
}

[[nodiscard]] bool fits(std::size_t offset_value, std::size_t count, std::size_t size) noexcept {
    return offset_value <= size && count <= size - offset_value;
}

using base::bytes::ByteReader;
using base::bytes::load_le16;
using base::bytes::load_le32;

/// Returns a reader at `at`, in the failed state if the offset is past the input.
///
/// @param bytes the whole file
/// @param at file offset of the record
/// @return the reader
[[nodiscard]] ByteReader reader_at(std::span<const uint8_t> bytes, std::size_t at) noexcept {
    ByteReader reader(bytes);
    reader.seek(at);
    return reader;
}

/// Decodes the file header; the caller has checked that it fits.
[[nodiscard]] on_disk::Header read_header(std::span<const uint8_t> bytes) noexcept {
    auto cursor = reader_at(bytes, 0);
    on_disk::Header header;
    header.version = cursor.u32();
    header.sequence_count = cursor.u32();
    header.reserved = cursor.u32();
    return header;
}

/// Reads the sequence header and advances past it. A short record fails the reader.
[[nodiscard]] on_disk::SequenceHeader read_sequence_header(ByteReader& cursor) noexcept {
    on_disk::SequenceHeader header;
    header.frame_count = cursor.u16();
    header.repeat_flags = cursor.u16();
    header.reserved = cursor.u32();
    const auto name = cursor.bytes(header.name.size());
    std::copy(name.begin(), name.end(), header.name.begin());
    return header;
}

[[nodiscard]] on_disk::FrameListItem
read_frame_list_item(std::span<const uint8_t> bytes, std::size_t at) noexcept {
    auto cursor = reader_at(bytes, at);
    on_disk::FrameListItem item;
    item.frame_offset = cursor.u32();
    item.duration = cursor.u32();
    return item;
}

/// Reads the frame record and advances past it. A short record fails the reader.
[[nodiscard]] on_disk::FrameInfo read_frame_info(ByteReader& cursor) noexcept {
    on_disk::FrameInfo info;
    // One check covers the record, rather than one per field: a file holds
    // hundreds or thousands of records.
    const auto record = cursor.bytes(layout::frame_record_bytes);
    if (!cursor.ok())
        return info;
    const uint8_t* const bytes = record.data();
    const auto signed_word = [bytes](std::size_t at) {
        return std::bit_cast<int16_t>(load_le16(bytes + at));
    };
    info.width = load_le16(bytes + offsetof(on_disk::FrameInfo, width));
    info.height = load_le16(bytes + offsetof(on_disk::FrameInfo, height));
    info.origin_x = signed_word(offsetof(on_disk::FrameInfo, origin_x));
    info.origin_y = signed_word(offsetof(on_disk::FrameInfo, origin_y));
    info.transparency_index = bytes[offsetof(on_disk::FrameInfo, transparency_index)];
    info.format = bytes[offsetof(on_disk::FrameInfo, format)];
    info.layer_count = bytes[offsetof(on_disk::FrameInfo, layer_count)];
    info.special_render_flag = bytes[offsetof(on_disk::FrameInfo, special_render_flag)];
    info.reserved = load_le32(bytes + offsetof(on_disk::FrameInfo, reserved));
    info.data_offset = load_le32(bytes + offsetof(on_disk::FrameInfo, data_offset));
    info.aux_plane_slot = load_le32(bytes + offsetof(on_disk::FrameInfo, aux_plane_slot));
    return info;
}

/// Sets the coverage of raw pixels: every pixel but the transparency index
/// is drawn.
///
/// @param pixels `count` palette indices
/// @param[out] coverage `count` bytes, 1 for a drawn pixel
/// @param count pixels
/// @param transparent the frame's transparency index
void cover_raw_pixels(
    const uint8_t* pixels, uint8_t* coverage, std::size_t count, uint8_t transparent
) noexcept {
    for (std::size_t index = 0; index < count; ++index)
        coverage[index] = pixels[index] != transparent ? 1U : 0U;
}

/// Why a row's commands do not decode, and the byte of the row it is about.
/// The message is null when they do.
struct RowFault {
    const char* message{};
    std::size_t at{};
};

/// Decodes the commands of one nonempty compressed row.
///
/// The row takes commands until they cover the frame's width, and those
/// commands must lie within the row's bytes.
///
/// @tparam Kept decoded to write the pixels; checked to write nothing
/// @param row the row's bytes, after its length word
/// @param size count of them
/// @param width the frame's width, in pixels
/// @param[out] pixels `width` palette indices; those a command skips are
///     left as they are. Null when only checking
/// @param[out] coverage `width` bytes, set to 1 for a written pixel; null
///     when `pixels` is
/// @return no message when the row decoded
template <PixelData Kept>
[[nodiscard]] RowFault decode_row(
    const uint8_t* row, std::size_t size, std::size_t width, uint8_t* pixels, uint8_t* coverage
) noexcept {
    std::size_t at = 0;
    std::size_t x = 0;
    while (x < width) {
        if (at == size)
            return {"nonempty compressed GAF row does not cover its width", at};
        const unsigned command = row[at++];
        if ((command & compression::transparent_flag) != 0) {
            x += command >> compression::transparent_shift;
            continue;
        }
        const bool repeated = (command & compression::repeat_flag) != 0;
        const std::size_t run = (command >> compression::counted_shift) + compression::counted_bias;
        const std::size_t count = std::min(run, width - x);
        const std::size_t stored = repeated ? 1 : count;
        if (stored > size - at)
            return {
                repeated ? "repeated GAF run lacks its value"
                         : "literal GAF run lacks visible bytes",
                at - 1
            };
        if constexpr (Kept == PixelData::decoded) {
            if (repeated)
                std::memset(pixels + x, row[at], count);
            else
                std::memcpy(pixels + x, row + at, count);
            std::memset(coverage + x, 1, count);
        }
        at += stored;
        x += count;
    }
    return {};
}

class Parser {
  public:

    Parser(
        std::span<const uint8_t> bytes,
        PixelData pixels,
        uint16_t largest_side = UINT16_MAX,
        Game game = Game::totala,
        std::size_t deepest = limit::nesting_depth,
        std::vector<FrameSource>* sources = nullptr
    )
        : bytes_(bytes), pixels_(pixels), largest_side_(largest_side), game_(game),
          deepest_(deepest), sources_(sources) {}

    /// Parses the whole file into an archive, or returns the first error.
    [[nodiscard]] ParseResult run() {
        std::size_t count = 0;
        Archive archive;
        if (!read_sequence_table(archive, count))
            return ParseResult{std::nullopt, error_};
        archive.sequences.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            Sequence sequence;
            if (!parse_sequence(sequence_offset(index), sequence))
                return ParseResult{std::nullopt, error_};
            archive.sequences.push_back(std::move(sequence));
        }
        return ParseResult{std::move(archive), std::nullopt};
    }

    /// Parses the sequence at `index` of the file's sequence table, or returns the first error.
    [[nodiscard]] SequenceResult run_one(std::size_t index) {
        std::size_t count = 0;
        Archive archive;
        if (!read_sequence_table(archive, count))
            return SequenceResult{std::nullopt, error_};
        if (index >= count)
            return SequenceResult{
                std::nullopt,
                Error{
                    ErrorCode::offset_out_of_range,
                    offsetof(on_disk::Header, sequence_count),
                    "GAF sequence index is past the sequence count",
                    FilePart::file_header
                }
            };
        Sequence sequence;
        if (!parse_sequence(sequence_offset(index), sequence))
            return SequenceResult{std::nullopt, error_};
        return SequenceResult{std::move(sequence), std::nullopt};
    }

    /// Reads just the pointers and records leading to the named picture.
    [[nodiscard]] std::optional<on_disk::FrameInfo> first_frame(std::string_view name) {
        Archive archive;
        std::size_t count{};
        if (!read_sequence_table(archive, count))
            return std::nullopt;
        const auto fold = [](uint8_t c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
        for (std::size_t index = 0; index < count; ++index) {
            auto cursor = reader_at(bytes_, sequence_offset(index));
            const auto record = read_sequence_header(cursor);
            if (!cursor.ok())
                return std::nullopt;
            const auto end = std::find(record.name.begin(), record.name.end(), uint8_t{});
            if (!std::ranges::equal(
                    record.name.begin(),
                    end,
                    name.begin(),
                    name.end(),
                    std::ranges::equal_to{},
                    fold,
                    fold
                ))
                continue;

            cursor.seek(cursor.u32());
            auto info = read_frame_info(cursor);
            if (info.layer_count) {
                cursor.seek(cursor.u32_at(info.data_offset));
                info = read_frame_info(cursor);
            }
            if (!cursor.ok())
                return std::nullopt;
            return info;
        }
        return std::nullopt;
    }

  private:

    std::span<const uint8_t> bytes_;
    PixelData pixels_ = PixelData::decoded;
    uint16_t largest_side_ = UINT16_MAX; // widest and tallest frame or layer accepted
    Game game_ = Game::totala;
    std::size_t deepest_ = limit::nesting_depth; // levels of records accepted
    std::vector<FrameSource>* sources_ = nullptr;
    std::optional<Error> error_;
    std::size_t total_frame_records_ = 0;
    std::size_t total_decoded_bytes_ = 0;
    // The records with layers that lead to the one being read, outermost
    // first. Fewer than deepest_ of them, so a search is short.
    std::vector<std::size_t> active_frame_offsets_;

    /// Reads the file header into `archive` and the sequence count into `count`, after
    /// checking the input's size, the count and the pointer table.
    [[nodiscard]] bool read_sequence_table(Archive& archive, std::size_t& count) {
        if (bytes_.size() > limit::input_bytes)
            return set_error(
                ErrorCode::input_limit, FilePart::file_header, 0, "GAF input exceeds 256 MiB limit"
            );
        if (!fits(0, layout::header_bytes, bytes_.size()))
            return set_error(
                ErrorCode::truncated, FilePart::file_header, 0, "truncated GAF header"
            );

        const auto header = read_header(bytes_);
        archive.version = header.version;
        archive.raw_sequence_count = header.sequence_count;
        archive.header_sequence_count =
            std::bit_cast<int16_t>(static_cast<uint16_t>(archive.raw_sequence_count));
        archive.reserved = header.reserved;

        // The count is the header word's low 16 bits, signed; zero or less loads none.
        count = archive.header_sequence_count > 0
                    ? static_cast<std::size_t>(archive.header_sequence_count)
                    : 0U;
        if (!fits(layout::header_bytes, count * pointer_bytes, bytes_.size()))
            return set_error(
                ErrorCode::truncated,
                FilePart::file_header,
                layout::header_bytes,
                "truncated GAF sequence pointer table"
            );
        if (count > limit::sequences)
            return set_error(
                ErrorCode::sequence_limit,
                FilePart::file_header,
                offsetof(on_disk::Header, sequence_count),
                "GAF sequence count exceeds portable limit"
            );
        return true;
    }

    /// Returns the offset the sequence pointer table holds for sequence `index`.
    [[nodiscard]] std::size_t sequence_offset(std::size_t index) const noexcept {
        return static_cast<std::size_t>(
            load_le32(bytes_.data() + layout::header_bytes + index * pointer_bytes)
        );
    }

    [[nodiscard]] bool
    set_error(ErrorCode code, FilePart part, std::size_t at, const char* message) {
        error_ = Error{code, at, message, part};
        return false;
    }

    /// Parses the sequence header at `at` and every frame it lists into `output`.
    [[nodiscard]] bool parse_sequence(std::size_t at, Sequence& output) {
        if (!fits(at, layout::sequence_header_bytes, bytes_.size())) {
            return set_error(
                ErrorCode::offset_out_of_range,
                FilePart::sequence,
                at,
                "GAF sequence header is outside input"
            );
        }
        auto cursor = reader_at(bytes_, at);
        const auto record = read_sequence_header(cursor);
        const auto frame_count = static_cast<std::size_t>(record.frame_count);
        const auto table_at = at + layout::sequence_header_bytes;
        if (!fits(table_at, frame_count * layout::frame_list_item_bytes, bytes_.size())) {
            return set_error(
                ErrorCode::truncated, FilePart::sequence, table_at, "truncated GAF frame table"
            );
        }
        if (frame_count > limit::frames_per_sequence ||
            frame_count > limit::total_frame_records - total_frame_records_) {
            return set_error(
                ErrorCode::frame_limit,
                FilePart::sequence,
                at,
                "GAF frame count exceeds portable limit"
            );
        }
        output.repeat_flags = record.repeat_flags;
        output.reserved = record.reserved;
        const auto terminator = std::find(record.name.begin(), record.name.end(), uint8_t{0});
        output.name.assign(
            reinterpret_cast<const char*>(record.name.data()),
            static_cast<std::size_t>(terminator - record.name.begin())
        );
        output.frames.reserve(frame_count);
        for (std::size_t index = 0; index < frame_count; ++index) {
            const auto item_at = table_at + index * layout::frame_list_item_bytes;
            const auto item = read_frame_list_item(bytes_, item_at);
            const auto frame_at = static_cast<std::size_t>(item.frame_offset);
            if (!parse_frame(frame_at, item.duration, 1, output.frames.emplace_back()))
                return false;
        }
        return true;
    }

    /// Parses the frame record at `at`, its layers or its pixels into `output`.
    ///
    /// @param at file offset of the record
    /// @param duration_word the frame-list item's second word; 0 for a layer
    /// @param depth the record's level: 1 for a sequence's frame, 2 for its layers
    /// @param[out] output the frame
    /// @return true when the frame and its layers parsed; else the error is set
    [[nodiscard]] bool
    parse_frame(std::size_t at, uint32_t duration_word, std::size_t depth, Frame& output) {
        if (total_frame_records_ >= limit::total_frame_records)
            return set_error(
                ErrorCode::frame_limit,
                FilePart::frame_record,
                at,
                "GAF total frame-record count exceeds limit"
            );
        if (std::ranges::find(active_frame_offsets_, at) != active_frame_offsets_.end())
            return set_error(
                ErrorCode::pointer_cycle, FilePart::frame_record, at, "GAF layer pointer cycle"
            );
        ++total_frame_records_;
        if (!fits(at, layout::frame_record_bytes, bytes_.size()))
            return set_error(
                ErrorCode::offset_out_of_range,
                FilePart::frame_record,
                at,
                "GAF frame record is outside input"
            );

        auto cursor = reader_at(bytes_, at);
        const auto info = read_frame_info(cursor);
        output.width = info.width;
        output.height = info.height;
        output.origin_x = info.origin_x;
        output.origin_y = info.origin_y;
        output.transparency_index = info.transparency_index;
        output.format_byte = info.format;
        output.pixel_format = layout_of(info.format, game_);
        output.compressed = compressed_indices(output.pixel_format);
        output.layer_count = info.layer_count;
        output.special_render_flag = info.special_render_flag;
        output.reserved = info.reserved;
        output.aux_plane_slot = info.aux_plane_slot;
        // Only the duration word's low 16 bits are used.
        output.duration = static_cast<uint16_t>(duration_word);
        // The record lies within the input, which is at most limit::input_bytes.
        if (sources_ != nullptr)
            sources_->push_back({static_cast<uint32_t>(at), info.data_offset, duration_word});
        const auto data_at = static_cast<std::size_t>(info.data_offset);

        if (output.width > largest_side_ || output.height > largest_side_)
            return set_error(
                ErrorCode::side_limit,
                FilePart::frame_record,
                at,
                "GAF frame is wider or taller than allowed"
            );
        const auto pixel_count =
            static_cast<std::size_t>(output.width) * static_cast<std::size_t>(output.height);
        if (pixel_count > limit::pixels_per_frame)
            return set_error(
                ErrorCode::pixel_limit,
                FilePart::frame_record,
                at,
                "GAF frame pixels exceed portable limit"
            );

        if (output.layer_count != 0) {
            if (depth >= deepest_)
                return set_error(
                    ErrorCode::nesting_limit,
                    FilePart::frame_record,
                    at,
                    "GAF layer nesting exceeds limit"
                );
            const auto layer_count = static_cast<std::size_t>(output.layer_count);
            if (!fits(data_at, layer_count * pointer_bytes, bytes_.size()))
                return set_error(
                    ErrorCode::offset_out_of_range,
                    FilePart::layer_table,
                    data_at,
                    "GAF layer pointer table is outside input"
                );
            active_frame_offsets_.push_back(at);
            output.layers.reserve(layer_count);
            for (std::size_t index = 0; index < layer_count; ++index) {
                const auto layer_at = static_cast<std::size_t>(
                    load_le32(bytes_.data() + data_at + index * pointer_bytes)
                );
                if (!parse_frame(layer_at, 0, depth + 1, output.layers.emplace_back()))
                    return false;
            }
            active_frame_offsets_.pop_back();
            return true;
        }

        // The frame's samples, or every row's length and bytes, must be in
        // the file before its buffers are made. Where they lie is kept, so
        // that the frame can be read again on its own.
        const bool wide = truecolour(output.pixel_format);
        const bool runs = output.pixel_format == PixelFormat::index8_runs;
        const auto stored_bytes = wide ? pixel_count * 2 : pixel_count;
        const bool checked = pixels_ == PixelData::checked;
        std::size_t rows_end = 0;
        if (pixel_count != 0) {
            std::size_t data_bytes = stored_bytes;
            if (output.compressed) {
                const bool present =
                    runs      ? runs_rows_present(data_at, output.height, rows_end)
                    : checked ? check_compressed(data_at, output, rows_end)
                              : compressed_rows_present(data_at, output.height, rows_end);
                if (!present)
                    return false;
                data_bytes = rows_end - data_at;
            } else if (!fits(data_at, stored_bytes, bytes_.size())) {
                return set_error(
                    ErrorCode::truncated, FilePart::pixels, data_at, "truncated raw GAF pixels"
                );
            }
            // Both lie within the input, which is at most limit::input_bytes.
            output.pixel_data_offset = static_cast<uint32_t>(data_at);
            output.pixel_data_bytes = static_cast<uint32_t>(data_bytes);
        }

        // A checked frame keeps nothing: raw samples need only lie in the
        // file, compressed rows were checked above, and runs are checked
        // here without being written.
        if (checked)
            return pixel_count == 0 || !runs || decode_runs(data_at, output, nullptr, nullptr);
        // Only kept samples count towards the decoded total.
        const auto kept_bytes = wide ? decoded_bytes_per_sample : decoded_bytes_per_pixel;
        if (pixel_count > (limit::total_decoded_bytes - total_decoded_bytes_) / kept_bytes) {
            return set_error(
                ErrorCode::pixel_limit,
                FilePart::frame_record,
                at,
                "GAF decoded buffers exceed portable limit"
            );
        }
        total_decoded_bytes_ += pixel_count * kept_bytes;
        output.coverage.assign(pixel_count, 0);
        if (pixel_count == 0)
            return true;
        if (output.compressed) {
            output.pixels.assign(pixel_count, output.transparency_index);
            return runs
                       ? decode_runs(data_at, output, output.pixels.data(), output.coverage.data())
                       : decode_compressed<PixelData::decoded>(
                             data_at, output, output.pixels.data(), output.coverage.data(), rows_end
                         );
        }
        output.pixels.resize(stored_bytes);
        std::memcpy(output.pixels.data(), bytes_.data() + data_at, stored_bytes);
        if (wide) {
            cover_truecolour(
                output.pixels.data(), output.coverage.data(), pixel_count, output.pixel_format
            );
            return true;
        }
        cover_raw_pixels(
            output.pixels.data(), output.coverage.data(), pixel_count, output.transparency_index
        );
        return true;
    }

    /// Checks that `height` rows of row-compressed pixels, each a length
    /// word and that many bytes, lie in the file from `at`.
    ///
    /// @param at file offset of the first row's length word
    /// @param height count of rows
    /// @param[out] end the file offset after the last row; set only when
    ///     every row lies in the file
    /// @return true when every row lies in the file; else the error is set
    [[nodiscard]] bool
    compressed_rows_present(std::size_t at, std::size_t height, std::size_t& end) {
        std::size_t row_at = at;
        for (std::size_t y = 0; y < height; ++y) {
            if (!fits(row_at, row_length_bytes, bytes_.size()))
                return set_error(
                    ErrorCode::truncated,
                    FilePart::rows,
                    row_at,
                    "truncated compressed GAF row length"
                );
            const auto encoded_bytes = static_cast<std::size_t>(load_le16(bytes_.data() + row_at));
            row_at += row_length_bytes;
            if (!fits(row_at, encoded_bytes, bytes_.size()))
                return set_error(
                    ErrorCode::truncated,
                    FilePart::rows,
                    row_at,
                    "truncated compressed GAF row data"
                );
            row_at += encoded_bytes;
        }
        end = row_at;
        return true;
    }

    /// Checks a frame's row-compressed pixels, writing nothing.
    ///
    /// One walk checks both that the rows lie in the file and that their
    /// commands cover the frame. A file that fails is walked again as a
    /// decoded parse walks it, so that both give the same error.
    ///
    /// @param at file offset of the first row's length word
    /// @param output the frame's size
    /// @param[out] end the file offset after the last row; set only on success
    /// @return true when every row can be decoded; else the error is set
    [[nodiscard]] bool check_compressed(std::size_t at, const Frame& output, std::size_t& end) {
        if (decode_compressed<PixelData::checked>(at, output, nullptr, nullptr, end))
            return true;
        // A row outside the file is reported before a command that is wrong.
        std::size_t unused = 0;
        static_cast<void>(compressed_rows_present(at, output.height, unused));
        return false;
    }

  public:

    /// Decodes the row-compressed pixels at `at` of `output`, a frame of
    /// output.width by output.height, into `pixels` and `coverage`.
    ///
    /// Every row's length word and commands are checked against the input,
    /// and a nonempty row must cover the frame's width.
    ///
    /// @tparam Kept decoded to write the pixels; checked to check the rows
    ///     and write nothing
    /// @param at input offset of the first row's length word
    /// @param output the frame's size
    /// @param[out] pixels width * height palette indices, filled beforehand
    ///     with the transparency index; null when only checking
    /// @param[out] coverage width * height bytes, zero beforehand; null
    ///     when `pixels` is
    /// @param[out] end the input offset after the last row; set only on success
    /// @return true when every row decoded; else error() holds why
    template <PixelData Kept>
    [[nodiscard]] bool decode_compressed(
        std::size_t at, const Frame& output, uint8_t* pixels, uint8_t* coverage, std::size_t& end
    ) {
        std::size_t row_at = at;
        const auto width = static_cast<std::size_t>(output.width);
        const uint8_t* const input = bytes_.data();
        const std::size_t input_size = bytes_.size();
        for (std::size_t y = 0; y < output.height; ++y) {
            if (!fits(row_at, row_length_bytes, input_size))
                return set_error(
                    ErrorCode::truncated,
                    FilePart::rows,
                    row_at,
                    "truncated compressed GAF row length"
                );
            const auto encoded_bytes = static_cast<std::size_t>(load_le16(input + row_at));
            row_at += row_length_bytes;
            if (!fits(row_at, encoded_bytes, input_size))
                return set_error(
                    ErrorCode::truncated,
                    FilePart::rows,
                    row_at,
                    "truncated compressed GAF row data"
                );
            const auto row_end = row_at + encoded_bytes;
            // A zero byte count encodes a fully transparent row.
            if (encoded_bytes == 0)
                continue;
            const RowFault fault =
                Kept == PixelData::decoded
                    ? decode_row<Kept>(
                          input + row_at,
                          encoded_bytes,
                          width,
                          pixels + y * width,
                          coverage + y * width
                      )
                    : decode_row<Kept>(input + row_at, encoded_bytes, width, nullptr, nullptr);
            if (fault.message != nullptr)
                return set_error(
                    ErrorCode::malformed_compression,
                    FilePart::rows,
                    row_at + fault.at,
                    fault.message
                );
            row_at = row_end;
        }
        end = row_at;
        return true;
    }

    /// Checks that `height` rows of alternating runs lie in the file from `at`.
    ///
    /// A row's length is one byte when that byte is below 128, and two bytes
    /// otherwise: the low 7 bits of the first and the whole second byte.
    ///
    /// @param at file offset of the first row's length
    /// @param height count of rows
    /// @param[out] end the file offset after the last row; set only when
    ///     every row lies in the file
    /// @return true when every row lies in the file; else the error is set
    [[nodiscard]] bool runs_rows_present(std::size_t at, std::size_t height, std::size_t& end) {
        std::size_t row_at = at;
        for (std::size_t y = 0; y < height; ++y) {
            std::size_t length = 0;
            std::size_t header = 0;
            if (!run_row_length(row_at, length, header))
                return false;
            row_at += header;
            if (!fits(row_at, length, bytes_.size()))
                return set_error(
                    ErrorCode::truncated, FilePart::rows, row_at, "truncated GAF run row"
                );
            row_at += length;
        }
        end = row_at;
        return true;
    }

    /// Reads one alternating-run row length at `at`.
    ///
    /// @param at file offset of the length
    /// @param[out] length the row's payload bytes
    /// @param[out] header 1 or 2, the bytes the length itself took
    /// @return true when the length lies in the file; else the error is set
    [[nodiscard]] bool run_row_length(std::size_t at, std::size_t& length, std::size_t& header) {
        if (!fits(at, 1, bytes_.size()))
            return set_error(
                ErrorCode::truncated, FilePart::rows, at, "truncated GAF run row length"
            );
        const auto first = bytes_[at];
        if ((first & 0x80U) == 0) {
            length = first;
            header = 1;
            return true;
        }
        if (!fits(at, 2, bytes_.size()))
            return set_error(
                ErrorCode::truncated, FilePart::rows, at, "truncated GAF run row length"
            );
        length = (static_cast<std::size_t>(first & 0x7fU) << 8U) | bytes_[at + 1];
        header = 2;
        return true;
    }

    /// Decodes the alternating-run pixels at `at` of `output` into `pixels`
    /// and `coverage`.
    ///
    /// A row whose length is zero is transparent. Otherwise the first byte is
    /// a count and is used only when another byte of the row follows it.
    /// Counts then alternate, beginning with a transparent skip. A literal
    /// count is followed by that many indices, of which only the ones that
    /// fit on the row are written. A count that lands on or past the row's
    /// last pixel ends the row. Indices a row never writes stay the
    /// transparency index, with no coverage.
    ///
    /// @param at input offset of the first row's length
    /// @param output the frame's size
    /// @param[out] pixels width * height palette indices, filled beforehand
    ///     with the transparency index; null to check the rows and write nothing
    /// @param[out] coverage width * height bytes, zero beforehand; null
    ///     when `pixels` is
    /// @return true when every row decoded; else error() holds why
    [[nodiscard]] bool
    decode_runs(std::size_t at, const Frame& output, uint8_t* pixels, uint8_t* coverage) {
        std::size_t row_at = at;
        const auto width = static_cast<std::size_t>(output.width);
        const uint8_t* const input = bytes_.data();
        for (std::size_t y = 0; y < output.height; ++y) {
            std::size_t encoded = 0;
            std::size_t header = 0;
            if (!run_row_length(row_at, encoded, header))
                return false;
            row_at += header;
            if (!fits(row_at, encoded, bytes_.size()))
                return set_error(
                    ErrorCode::truncated, FilePart::rows, row_at, "truncated GAF run row"
                );
            const auto row_end = row_at + encoded;
            if (encoded != 0) {
                std::size_t cursor = 1;
                std::size_t count = input[row_at];
                bool transparent = true;
                std::size_t x = 0;
                while (cursor < encoded && x < width) {
                    if (transparent) {
                        if (count >= width - x)
                            break;
                        x += count;
                        count = input[row_at + cursor];
                        ++cursor;
                        transparent = false;
                        continue;
                    }
                    const auto fitted = std::min(count, width - x);
                    if (fitted > encoded - cursor) {
                        return set_error(
                            ErrorCode::malformed_compression,
                            FilePart::rows,
                            row_at + cursor,
                            "literal GAF run lacks its indices"
                        );
                    }
                    if (pixels != nullptr && fitted != 0) {
                        std::memcpy(pixels + y * width + x, input + row_at + cursor, fitted);
                        std::memset(coverage + y * width + x, 1, fitted);
                    }
                    cursor += fitted;
                    x += fitted;
                    if (x >= width || cursor >= encoded)
                        break;
                    count = input[row_at + cursor];
                    ++cursor;
                    transparent = true;
                }
            }
            row_at = row_end;
        }
        return true;
    }

    /// Returns the first error, once a step has failed.
    [[nodiscard]] const std::optional<Error>& error() const noexcept { return error_; }
};

/// What render_ranged reads a simple frame's pixel data through, and the
/// buffers it decodes the frame into, kept from one simple frame to the
/// next.
struct RangedPixels {
    const ReadHooks* reader{};
    std::vector<uint8_t> bytes; ///< a compressed frame's rows, as read
    std::vector<uint8_t> pixels;
    std::vector<uint8_t> coverage;
};

/// Reads a simple frame's pixel data and decodes it into `ranged`'s pixels
/// and coverage, as `parse` decodes it.
///
/// @param source simple frame of width * height pixels, at least one
/// @param[in,out] ranged the read and the buffers
/// @param[out] error why it failed, its offset from the start of the file
/// @return true when the pixels and coverage were decoded
[[nodiscard]] bool read_simple_frame(const Frame& source, RangedPixels& ranged, Error& error) {
    const auto pixel_count = static_cast<std::size_t>(source.width) * source.height;
    const auto data_at = static_cast<std::size_t>(source.pixel_data_offset);
    const auto data_bytes = static_cast<std::size_t>(source.pixel_data_bytes);
    const bool wide = truecolour(source.pixel_format);
    const auto stored_bytes = wide ? pixel_count * 2 : pixel_count;
    if (data_bytes > limit::input_bytes || (!source.compressed && data_bytes != stored_bytes)) {
        error = {ErrorCode::truncated, data_at, "GAF frame pixel data does not fit its size"};
        return false;
    }
    const auto read_range = [&ranged](uint32_t at, std::span<uint8_t> output) {
        return ranged.reader->read != nullptr &&
               ranged.reader->read(ranged.reader->context, at, output);
    };
    if (!source.compressed) {
        // A raw frame's pixel data is its pixels: one byte, or two for a
        // 16-bit sample.
        ranged.pixels.resize(stored_bytes);
        ranged.coverage.resize(pixel_count);
        if (!read_range(source.pixel_data_offset, ranged.pixels)) {
            error = {ErrorCode::unreadable, data_at, "GAF frame pixels could not be read"};
            return false;
        }
        if (wide) {
            cover_truecolour(
                ranged.pixels.data(), ranged.coverage.data(), pixel_count, source.pixel_format
            );
        } else {
            cover_raw_pixels(
                ranged.pixels.data(), ranged.coverage.data(), pixel_count, source.transparency_index
            );
        }
        return true;
    }
    ranged.bytes.resize(data_bytes);
    if (!read_range(source.pixel_data_offset, ranged.bytes)) {
        error = {ErrorCode::unreadable, data_at, "GAF frame rows could not be read"};
        return false;
    }
    ranged.pixels.assign(pixel_count, source.transparency_index);
    ranged.coverage.assign(pixel_count, 0);
    Parser rows(ranged.bytes, PixelData::decoded);
    std::size_t rows_end = 0;
    const bool decoded =
        source.pixel_format == PixelFormat::index8_runs
            ? rows.decode_runs(0, source, ranged.pixels.data(), ranged.coverage.data())
            : rows.decode_compressed<PixelData::decoded>(
                  0, source, ranged.pixels.data(), ranged.coverage.data(), rows_end
              );
    if (!decoded) {
        error = *rows.error();
        error.offset += data_at;
        return false;
    }
    return true;
}

/// Where a frame's top left corner sits on the canvas, in pixels.
struct Corner {
    int32_t x = 0;
    int32_t y = 0;
};

/// Returns where `child` is drawn inside a parent whose top left is `parent`.
///
/// The child's top left is the parent's hotspot minus the child's origin.
///
/// @param parent canvas column and row of the parent's top left
/// @param parent_frame the parent
/// @param child the layer
/// @return the child's top left, in canvas pixels
[[nodiscard]] Corner
child_corner(Corner parent, const Frame& parent_frame, const Frame& child) noexcept {
    return {
        parent.x + static_cast<int32_t>(parent_frame.origin_x) -
            static_cast<int32_t>(child.origin_x),
        parent.y + static_cast<int32_t>(parent_frame.origin_y) -
            static_cast<int32_t>(child.origin_y)
    };
}

/// The canvas a frame and its layers need: the union of their rectangles.
struct CanvasExtent {
    int64_t min_x = 0;
    int64_t min_y = 0;
    int64_t max_x = 0; ///< column just past the rightmost pixel
    int64_t max_y = 0; ///< row just past the bottom pixel
    bool any = false;
};

/// Includes one rectangle in `extent`. A rectangle with no pixels adds nothing.
///
/// @param[in,out] extent the union so far
/// @param left column of the rectangle's left edge
/// @param top row of the rectangle's top edge
/// @param width columns; zero or less adds nothing
/// @param height rows; zero or less adds nothing
void include_rect(
    CanvasExtent& extent, int64_t left, int64_t top, int64_t width, int64_t height
) noexcept {
    if (width <= 0 || height <= 0)
        return;
    const int64_t right = left + width;
    const int64_t bottom = top + height;
    if (!extent.any) {
        extent.min_x = left;
        extent.min_y = top;
        extent.max_x = right;
        extent.max_y = bottom;
        extent.any = true;
        return;
    }
    extent.min_x = std::min(extent.min_x, left);
    extent.min_y = std::min(extent.min_y, top);
    extent.max_x = std::max(extent.max_x, right);
    extent.max_y = std::max(extent.max_y, bottom);
}

/// Measures the canvas that holds `source` and every layer, placed as they are drawn.
///
/// @param source the frame, its top left at `corner`
/// @param corner canvas column and row of `source`'s top left before the canvas is shifted
/// @param[in,out] extent the union
/// @param[out] error why it failed
/// @param depth nesting depth of `source`, from 1
/// @return false when the layers nest deeper than the limit, or a frame's
///     layer count does not match its layers
[[nodiscard]] bool measure_canvas(
    const Frame& source, Corner corner, CanvasExtent& extent, Error& error, std::size_t depth
) {
    if (depth > limit::nesting_depth) {
        error = {ErrorCode::nesting_limit, 0, "GAF render nesting exceeds limit"};
        return false;
    }
    include_rect(extent, corner.x, corner.y, source.width, source.height);
    if (source.layers.empty())
        return true;
    if (source.layer_count != source.layers.size()) {
        error = {ErrorCode::frame_limit, 0, "GAF model layer count does not match layers"};
        return false;
    }
    for (const auto& layer : source.layers) {
        if (!measure_canvas(layer, child_corner(corner, source, layer), extent, error, depth + 1))
            return false;
    }
    return true;
}

/// Draws a frame and its layers into `destination` with its top left corner
/// at (`left`, `top`), clipped to the canvas.
///
/// @param source the frame
/// @param[in,out] destination the canvas
/// @param left canvas column of the frame's left edge
/// @param top canvas row of the frame's top edge
/// @param[out] error why it failed
/// @param depth nesting depth of `source`, from 1
/// @param ranged where a simple frame without its pixels reads them; null
///     when every simple frame holds its own
/// @return true when the frame was drawn
[[nodiscard]] bool render_into(
    const Frame& source,
    RenderedFrame& destination,
    int32_t left,
    int32_t top,
    Error& error,
    std::size_t depth,
    RangedPixels* ranged
) {
    if (depth > limit::nesting_depth) {
        error = {ErrorCode::nesting_limit, 0, "GAF render nesting exceeds limit"};
        return false;
    }
    if (source.layer_count != source.layers.size()) {
        error = {ErrorCode::frame_limit, 0, "GAF model layer count does not match layers"};
        return false;
    }
    if (source.layers.empty() && truecolour(source.pixel_format)) {
        error = {
            ErrorCode::truecolour,
            0,
            "16-bit frame is stored as samples and is not drawn as palette indices"
        };
        return false;
    }
    if (!source.layers.empty()) {
        for (const auto& layer : source.layers) {
            if (layer.special_render_flag != 0) {
                error = {
                    ErrorCode::unsupported_special_render,
                    0,
                    "GAF child requires unsupported special blending"
                };
                return false;
            }
            const Corner child = child_corner({left, top}, source, layer);
            if (!render_into(layer, destination, child.x, child.y, error, depth + 1, ranged))
                return false;
        }
        return true;
    }
    const auto expected = static_cast<std::size_t>(source.width) * source.height;
    // Plain pointers keep the per-pixel loop free of calls in unoptimised builds.
    const uint8_t* source_pixels = source.pixels.data();
    const uint8_t* source_coverage = source.coverage.data();
    const bool held = source.pixels.size() == expected && source.coverage.size() == expected;
    if (!held && ranged != nullptr && expected != 0) {
        if (!read_simple_frame(source, *ranged, error))
            return false;
        source_pixels = ranged->pixels.data();
        source_coverage = ranged->coverage.data();
    } else if (!held) {
        error = {
            ErrorCode::pixel_limit, 0, "GAF model pixel/coverage count does not match dimensions"
        };
        return false;
    }
    const auto destination_height = static_cast<int32_t>(destination.height);
    // Only the source columns that land inside the destination are copied.
    const int64_t first_x = std::max<int64_t>(0, -static_cast<int64_t>(left));
    const int64_t end_x = std::min<int64_t>(
        source.width, static_cast<int64_t>(destination.width) - static_cast<int64_t>(left)
    );
    uint8_t* const destination_pixels = destination.pixels.data();
    uint8_t* const destination_coverage = destination.coverage.data();
    for (int32_t y = 0; y < static_cast<int32_t>(source.height); ++y) {
        const auto destination_y = top + y;
        if (destination_y < 0 || destination_y >= destination_height)
            continue;
        const std::size_t source_row = static_cast<std::size_t>(y) * source.width;
        const std::size_t destination_row =
            static_cast<std::size_t>(destination_y) * destination.width;
        for (int64_t x = first_x; x < end_x; ++x) {
            const std::size_t source_index = source_row + static_cast<std::size_t>(x);
            if (source_coverage[source_index] == 0)
                continue;
            const std::size_t destination_index =
                destination_row + static_cast<std::size_t>(left + x);
            destination_pixels[destination_index] = source_pixels[source_index];
            destination_coverage[destination_index] = 1;
        }
    }
    return true;
}

/// Returns whether `value` fits in an int16.
///
/// @param value the number
/// @return true when it is between the int16 limits, inclusive
[[nodiscard]] bool fits_int16(int64_t value) noexcept {
    return value >= std::numeric_limits<int16_t>::min() &&
           value <= std::numeric_limits<int16_t>::max();
}

/// Returns whether `value` fits in an int32.
///
/// @param value the number
/// @return true when it is between the int32 limits, inclusive
[[nodiscard]] bool fits_int32(int64_t value) noexcept {
    return value >= std::numeric_limits<int32_t>::min() &&
           value <= std::numeric_limits<int32_t>::max();
}

/// Renders a frame and its layers onto a canvas that covers the frame and every layer.
///
/// The frame's origin moves by the columns and rows added above and to the
/// left, so drawing the result at the same point puts every layer where
/// drawing that layer at the point would. A frame whose layers fit inside it
/// keeps its size, origin and pixels. The canvas stays within the frame limits.
///
/// @param frame the frame
/// @param ranged where a simple frame without its pixels reads them; null
///     when every simple frame holds its own
/// @return the pixels, coverage, size and origin, or the first error
[[nodiscard]] RenderResult render_frame(const Frame& frame, RangedPixels* ranged) {
    CanvasExtent extent;
    Error error;
    if (!measure_canvas(frame, {0, 0}, extent, error, 1))
        return {std::nullopt, std::move(error)};
    const int64_t span_x = extent.any ? extent.max_x - extent.min_x : 0;
    const int64_t span_y = extent.any ? extent.max_y - extent.min_y : 0;
    const uint64_t pixel_count = static_cast<uint64_t>(span_x) * static_cast<uint64_t>(span_y);
    // The drawn frame keeps the same limits as a frame record: each side fits
    // the width and height fields, and the pixels fit in one frame.
    if (span_x < 0 || span_y < 0 || span_x > std::numeric_limits<uint16_t>::max() ||
        span_y > std::numeric_limits<uint16_t>::max() || pixel_count > limit::pixels_per_frame) {
        return {std::nullopt, Error{ErrorCode::pixel_limit, 0, "GAF render pixels exceed limit"}};
    }
    // Growing past the top or the left shifts the origin by the same amount.
    const int64_t shift_x = extent.any ? -extent.min_x : 0;
    const int64_t shift_y = extent.any ? -extent.min_y : 0;
    const int64_t origin_x = static_cast<int64_t>(frame.origin_x) + shift_x;
    const int64_t origin_y = static_cast<int64_t>(frame.origin_y) + shift_y;
    if (!fits_int32(shift_x) || !fits_int32(shift_y) || !fits_int16(origin_x) ||
        !fits_int16(origin_y)) {
        return {std::nullopt, Error{ErrorCode::pixel_limit, 0, "GAF render pixels exceed limit"}};
    }
    const auto width = static_cast<uint16_t>(span_x);
    const auto height = static_cast<uint16_t>(span_y);
    const auto pixels = static_cast<std::size_t>(pixel_count);
    RenderedFrame rendered{
        width,
        height,
        static_cast<int16_t>(origin_x),
        static_cast<int16_t>(origin_y),
        frame.transparency_index,
        std::vector<uint8_t>(pixels, frame.transparency_index),
        std::vector<uint8_t>(pixels, 0)
    };
    // A top-level frame's own special-render flag is ignored; only a child's
    // flag selects special rendering. The root rectangle sits at the shift:
    // how far the canvas grew past the frame's top or left.
    if (!render_into(
            frame,
            rendered,
            static_cast<int32_t>(shift_x),
            static_cast<int32_t>(shift_y),
            error,
            1,
            ranged
        ))
        return {std::nullopt, std::move(error)};
    return {std::move(rendered), std::nullopt};
}

} // namespace

ParseResult parse(
    std::span<const uint8_t> bytes,
    PixelData pixels,
    uint16_t largest_side,
    Game game,
    std::size_t deepest,
    std::vector<FrameSource>* sources
) {
    return Parser(bytes, pixels, largest_side, game, deepest, sources).run();
}

SequenceResult parse_sequence(std::span<const uint8_t> bytes, std::size_t index, Game game) {
    return Parser(bytes, PixelData::decoded, UINT16_MAX, game).run_one(index);
}

std::optional<on_disk::FrameInfo>
first_frame_info(std::span<const uint8_t> bytes, std::string_view name) {
    return Parser(bytes, PixelData::checked).first_frame(name);
}

const Frame* frame_at(const Sequence* sequence, int32_t index) noexcept {
    if (sequence == nullptr || index < 0)
        return nullptr;
    // A nonnegative index is compared with the frame count as unsigned.
    if (static_cast<uint32_t>(index) >= sequence->frames.size())
        return nullptr;
    return &sequence->frames[static_cast<std::size_t>(index)];
}

RenderResult render_normal(const Frame& frame) {
    return render_frame(frame, nullptr);
}

RenderResult render_ranged(const Frame& frame, const ReadHooks& reader) {
    RangedPixels ranged;
    ranged.reader = &reader;
    return render_frame(frame, &ranged);
}

uint64_t decoded_bytes(const Frame& frame) noexcept {
    if (frame.layers.empty()) {
        const auto kept =
            truecolour(frame.pixel_format) ? decoded_bytes_per_sample : decoded_bytes_per_pixel;
        return uint64_t{frame.width} * uint64_t{frame.height} * kept;
    }
    uint64_t total = 0;
    for (const auto& layer : frame.layers)
        total += decoded_bytes(layer);
    return total;
}

uint64_t decoded_bytes(const Archive& archive) noexcept {
    uint64_t total = 0;
    for (const auto& sequence : archive.sequences)
        for (const auto& frame : sequence.frames)
            total += decoded_bytes(frame);
    return total;
}

namespace {

void stamp_palette(Frame& frame, uint32_t handle) noexcept {
    frame.palette_handle = handle;
    for (auto& layer : frame.layers)
        stamp_palette(layer, handle);
}

} // namespace

void bind_palette(Archive& archive, uint32_t handle) noexcept {
    archive.palette_handle = handle;
    for (auto& sequence : archive.sequences)
        for (auto& frame : sequence.frames)
            stamp_palette(frame, handle);
}

} // namespace oa::formats::gaf
