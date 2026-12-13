// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bink f movies. A frame is a picture of blue, green, red and a zero byte,
// and each sound track is interleaved signed 16-bit samples.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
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
    /// A frame's picture or sound data does not follow the Bink f rules.
    bad_frame,
    /// The movie is larger than the limits passed to open.
    limits,
};

/// Largest movie open() will accept, unless a caller passes its own.
///
/// The defaults cover the movies the game ships: 640 by 480, a few thousand
/// frames, and a frame packet of a quarter mebibyte. A steady decode of that
/// picture stays near 8 MB. Pass a larger `Limits` for a movie beyond that.
struct Limits {
    /// Widest picture, in pixels.
    uint32_t max_width = 640;
    /// Tallest picture, in pixels.
    uint32_t max_height = 480;
    /// Most frames in one movie.
    uint32_t max_frames = 4096;
    /// Most bytes in one frame packet, including its sound.
    uint32_t max_frame_bytes = 256 * 1024;
};

/// What a movie says about itself.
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
    /// Sound tracks stored ahead of each picture.
    uint32_t audio_track_count = 0;
};

/// Signed 16-bit sound for one track of one frame. Samples are interleaved.
struct Sound {
    /// Samples per second. Zero when the track declares no rate.
    uint32_t rate = 0;
    /// 1 or 2.
    uint32_t channels = 0;
    /// Interleaved samples. Empty when this frame carries no sound.
    std::vector<int16_t> samples;
};

/// One decoded frame. `pixels` is packed blue, green, red, zero.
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
    /// One entry per sound track, in the order the file stores them.
    std::vector<Sound> sound;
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

/// Bytes in one piece of a movie that was cut every mebibyte.
inline constexpr uint32_t kPieceBytes = 1048576;

/// Reads `destination.size()` bytes at `offset` from a movie.
///
/// Return false when the bytes cannot be read. `destination` is then unused.
using ReadFn = bool (*)(void* context, uint64_t offset, std::span<uint8_t> destination);

/// Joins a movie that was cut into pieces of `kPieceBytes`.
///
/// The first piece holds the header. Every piece except the last is exactly
/// one mebibyte. The header's file-size word plus 8 is the sum of the pieces.
/// On failure `movie` is left unchanged.
///
/// @param pieces the pieces, in order
/// @param[out] movie the joined bytes
/// @return none when the pieces form the movie the header describes
[[nodiscard]] Error
join(std::span<const std::span<const uint8_t>> pieces, std::vector<uint8_t>& movie);

struct AudioState;

/// Reads a Bink f movie.
///
/// Frames are drawn in order. Asking for the frame just drawn paints it
/// again, including the same samples. Asking for an earlier frame draws the
/// movie again from the start. A later frame decodes each frame in between,
/// because those pictures are what the later one copies from, and paints
/// only the frame that was asked for.
class Reader {
  public:

    /// Builds a reader that holds no movie.
    Reader();

    /// Releases the movie.
    ~Reader();

    /// Moves a reader. The moved-from reader must not be used.
    ///
    /// @param other the reader to move from
    Reader(Reader&& other) noexcept;

    /// Moves a reader. The moved-from reader must not be used.
    ///
    /// @param other the reader to move from
    /// @return this reader
    Reader& operator=(Reader&& other) noexcept;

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

    /// Opens a movie read on demand.
    ///
    /// The header and the frame index are read during open. Each frame is
    /// read when it is drawn, into one reusable buffer. The reader does not
    /// keep a copy of the whole movie. `read` and `context` must stay usable
    /// while the reader is used. On failure `reader` is left unchanged.
    ///
    /// @param read fills a span from an absolute offset
    /// @param context passed through to `read`
    /// @param size byte length of the movie
    /// @param[out] reader the reader; unchanged when the result is not none
    /// @param limits the largest movie accepted
    /// @return none when the header and the frame index were read
    [[nodiscard]] static Error
    open(ReadFn read, void* context, uint64_t size, Reader& reader, Limits limits = {});

    /// Returns the movie opened into this reader.
    ///
    /// @return the movie, or a zero movie when open has not succeeded
    [[nodiscard]] const Movie& movie() const noexcept;

    /// Draws one frame and decodes its sound.
    ///
    /// @param index the frame, from 0
    /// @param[out] frame the picture and samples; unchanged when the result is not none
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

    /// Fills this reader from a header and a file length, or returns the reason.
    ///
    /// The frame packets themselves are not required to be in `header`.
    ///
    /// @param header the signature through the frame index
    /// @param file_size byte length of the whole movie
    /// @param limits the largest movie accepted
    /// @return none when the header and the frame index fit
    [[nodiscard]] Error parse(std::span<const uint8_t> header, uint64_t file_size, Limits limits);

    /// Draws the next frame. A null `frame` decodes it without painting.
    ///
    /// @param[out] frame the picture, or null to keep only the planes and sound state
    /// @return none when the frame was decoded
    [[nodiscard]] Error decode_next(Frame* frame);

    /// Copies the current planes and the last samples into `frame`.
    ///
    /// @param index the frame number
    /// @param[out] frame the picture and samples
    void present(uint32_t index, Frame& frame);

    /// Reads one frame packet into `packet`.
    ///
    /// @param index the frame number
    /// @param[out] packet the packet bytes
    /// @return none when the packet is in hand
    [[nodiscard]] Error load_packet(uint32_t index, std::span<const uint8_t>& packet);

    Movie movie_{};
    Limits limits_{};
    bool open_ = false;
    ReadFn read_ = nullptr;
    void* read_context_ = nullptr;
    uint64_t file_size_ = 0;
    std::span<const uint8_t> bytes_{};
    std::vector<uint8_t> packet_;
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
    std::unique_ptr<AudioState> audio_;
};

} // namespace oa::formats::bink
