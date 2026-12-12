// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bink f movies. A frame is a picture of blue, green, red and a zero byte.
// Sound packets are skipped; they are not samples.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa::formats::bink {

/// Why a movie or a frame was refused.
enum class Error : int32_t {
    none = 0,
    /// The bytes are not a Bink picture.
    not_bink,
    /// The bytes end before a header, an index or a frame that was asked for.
    truncated,
    /// The picture uses a layout this reader does not draw.
    unsupported,
    /// A frame's picture data does not follow the Bink f rules.
    bad_frame,
    /// The movie is larger than the limits passed to open.
    limits,
};

/// Largest movie open() will accept, unless a caller passes its own.
struct Limits {
    /// Widest picture, in pixels.
    uint32_t max_width = 4096;
    /// Tallest picture, in pixels.
    uint32_t max_height = 4096;
    /// Most frames in one movie.
    uint32_t max_frames = 100000;
    /// Most bytes in one frame packet, including its sound packet.
    uint32_t max_frame_bytes = 16 * 1024 * 1024;
};

/// What a movie says about itself. Sound is counted and not decoded.
struct Movie {
    /// Picture width, in pixels.
    uint32_t width = 0;
    /// Picture height, in pixels.
    uint32_t height = 0;
    /// Frames in the movie.
    uint32_t frame_count = 0;
    /// Numerator of the frame rate, in frames per `fps_denominator` seconds.
    uint32_t fps_numerator = 0;
    /// Denominator of the frame rate, in seconds.
    uint32_t fps_denominator = 0;
    /// Sound tracks stored ahead of each picture. Their bytes are skipped.
    uint32_t audio_track_count = 0;
};

/// One decoded picture. `pixels` is packed blue, green, red, zero.
struct Frame {
    /// Frame number, starting at 0.
    uint32_t index = 0;
    /// Picture width, in pixels.
    uint32_t width = 0;
    /// Picture height, in pixels.
    uint32_t height = 0;
    /// Bytes from one row of `pixels` to the next.
    uint32_t stride = 0;
    /// Rows of blue, green, red and zero. `stride` is `width` times 4.
    std::vector<uint8_t> pixels;
};

/// How many of each picture-block kind the frames decoded so far have used.
///
/// Kinds, in order: copy the previous picture, a 16 by 16 block, motion,
/// a colour run, motion plus a correction, an intra block, a solid colour,
/// motion plus a coded difference, a two-colour pattern, and raw colours.
/// A 16 by 16 block also counts its inner kind in `scaled`.
struct BlockCounts {
    /// 8 by 8 blocks, and 16 by 16 blocks, by kind.
    std::array<uint32_t, 10> kinds{};
    /// Inner kind of each 16 by 16 block that was drawn.
    std::array<uint32_t, 10> scaled{};
};

/// Reads a Bink f movie from a byte span the caller keeps alive.
///
/// Frames are drawn in order. Asking for the frame just drawn paints it
/// again. Asking for an earlier frame draws the movie again from the start.
/// A later frame draws each frame in between, because those pictures are
/// what the later one copies from.
class Reader {
  public:

    /// Builds a reader that holds no movie.
    Reader() = default;

    /// Moves a reader. The moved-from reader must not be used.
    Reader(Reader&&) noexcept = default;

    /// Moves a reader. The moved-from reader must not be used.
    ///
    /// @param other the reader to move from
    /// @return this reader
    Reader& operator=(Reader&&) noexcept = default;

    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    /// Opens a movie from the bytes of a whole file.
    ///
    /// `bytes` must stay alive while the reader is used. On failure `reader`
    /// is left unchanged. A transparency plane, a version other than f, or
    /// any flag bit is refused: shipped movies set none of those bits.
    ///
    /// @param bytes the file image
    /// @param[out] reader the reader; unchanged when the result is not none
    /// @param limits the largest movie accepted
    /// @return none when the header and the frame index fit in `bytes`
    [[nodiscard]] static Error
    open(std::span<const uint8_t> bytes, Reader& reader, Limits limits = {});

    /// Returns the movie opened into this reader.
    ///
    /// @return the movie, or a zero movie when open has not succeeded
    [[nodiscard]] const Movie& movie() const noexcept;

    /// Draws one frame.
    ///
    /// @param index the frame, from 0
    /// @param[out] frame the picture; unchanged when the result is not none
    /// @return none when the frame was drawn
    [[nodiscard]] Error decode(uint32_t index, Frame& frame);

    /// Returns the block kinds used by frames drawn since open, or since a
    /// draw that started again from the first frame.
    ///
    /// @return the counts
    [[nodiscard]] const BlockCounts& blocks() const noexcept;

    /// Returns a short reason for the last failed draw, or an empty string.
    ///
    /// @return the reason
    [[nodiscard]] const char* detail() const noexcept;

  private:

    struct Planes {
        std::vector<uint8_t> data[3];
    };

    /// Fills this reader from `bytes`, or returns the reason and leaves it empty.
    ///
    /// @param bytes the file image
    /// @param limits the largest movie accepted
    /// @return none when the header and the frame index fit
    [[nodiscard]] Error parse(std::span<const uint8_t> bytes, Limits limits);

    /// Draws the next frame into `frame` and keeps it as the previous picture.
    ///
    /// @param[out] frame the picture
    /// @return none when the frame was drawn
    [[nodiscard]] Error decode_next(Frame& frame);

    Movie movie_{};
    Limits limits_{};
    std::span<const uint8_t> bytes_{};
    std::vector<uint32_t> offsets_{};
    Planes plane_[2]{};
    int current_ = 0;
    bool have_previous_ = false;
    uint32_t next_ = 0;
    int y_stride_ = 0;
    int c_stride_ = 0;
    int y_rows_ = 0;
    int c_rows_ = 0;
    std::array<std::vector<uint8_t>, 9> bundle_bytes_{};
    int bundle_capacity_ = 0;
    BlockCounts counts_{};
    const char* detail_ = "";
};

} // namespace oa::formats::bink
