// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated PNG (APNG) writer over the project's zlib.
//
// A movie is a palette picture of a fixed size and a list of frames, each a
// whole picture in palette indices that the writer is handed in order. The
// file is a PNG whose image is the first frame, so a viewer that knows no
// animation shows that, followed by the animation's control chunks: acTL
// (the frame count and how often the movie plays), one fcTL before each
// frame (its rectangle, how long it shows, how it is laid over the frame
// before), the first frame's IDAT and every later frame's fdAT. Rows are
// stored with no filter, as PNG advises for palette pictures, and deflated as
// tightly as zlib can.
//
// Each frame after the first is stored as the smallest rectangle that holds
// every pixel that changed from the frame before. When the movie names a
// kept index, that palette entry is transparent, the frame is laid over the
// one before, and each pixel of the rectangle that did not change is stored
// as the kept index, so the frame before shows through it. Long runs of one
// index deflate to almost nothing, which keeps a movie of small moving marks
// over a still picture small. A frame equal to the one before adds its delay
// to that frame instead of being stored.
//
// The writer holds the deflated frames in memory and writes the file at the
// end, when the frame count is known. It opens no file.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace oa::formats::apng {

/// Most entries a palette holds.
inline constexpr std::size_t max_palette_entries = 256;
/// Longest side of a movie, in pixels: a bound the writer keeps.
inline constexpr uint32_t max_side = 16384;
/// Plays a movie loops for ever (acTL's num_plays 0).
inline constexpr uint32_t plays_for_ever = 0;
/// Longest delay one stored frame holds, in delay units.
inline constexpr uint16_t max_frame_delay = 0xffff;

/// One colour of a movie's palette.
struct Rgb {
    uint8_t r{};
    uint8_t g{};
    uint8_t b{};
};

/// What every frame of a movie shares.
struct MovieHeader {
    uint32_t width{};  ///< pixels, 1 to max_side
    uint32_t height{}; ///< pixels, 1 to max_side
    /// The palette, 1 to max_palette_entries colours. A frame's pixels index it.
    std::span<const Rgb> palette{};
    /// The palette entry that marks a pixel kept from the frame before. It is
    /// written transparent, and no frame may hold it. Empty stores every
    /// pixel of a frame's rectangle as it is.
    std::optional<uint8_t> kept_index{};
    /// Delay units in one second: a frame's delay is a count of them
    /// (fcTL's delay_den). 1 to 65535.
    uint16_t delay_units_per_second{};
    /// How often a viewer plays the movie; plays_for_ever loops it.
    uint32_t plays{};
};

/// Why a call refused its input.
enum class Refusal : uint8_t {
    none,          ///< nothing was refused
    not_started,   ///< add_frame, hold_last or finish came before start
    bad_header,    ///< a size, the palette, the kept index or the delay unit is out of range
    bad_frame,     ///< the pixels are not width times height, or index past the palette
    kept_in_frame, ///< a pixel holds the kept index
    bad_delay,     ///< a delay of 0 units
    deflate,       ///< zlib could not deflate a frame
    too_large,     ///< the file would pass what a PNG chunk or a size_t can count
};

/// Returns a short English description of a refusal.
///
/// @param refusal the refusal
/// @return a static, lower-case phrase, such as "a pixel holds the kept index"
[[nodiscard]] const char* refusal_text(Refusal refusal) noexcept;

/// Builds an APNG file from frames handed over in order.
class Writer {
  public:

    /// Starts a movie, dropping any frames of a movie before.
    ///
    /// @param header the movie's size, palette, kept index, delay unit and plays
    /// @return true when the header is in range; on false the writer holds no movie
    [[nodiscard]] bool start(const MovieHeader& header);

    /// Adds the next frame.
    ///
    /// The first frame is stored whole. A later one is stored as the
    /// rectangle of what changed; a frame with no change lengthens the frame
    /// before by `delay`, as far as max_frame_delay, and is otherwise stored as
    /// one kept pixel (or one unchanged pixel, with no kept index).
    ///
    /// @param pixels width times height palette indices, row by row from the top
    /// @param delay how long the frame shows, in delay units, at least 1
    /// @return true when the frame was taken; on false the movie is as it was
    [[nodiscard]] bool add_frame(std::span<const uint8_t> pixels, uint16_t delay);

    /// Sets how long the last frame stored shows, such as a longer hold at
    /// the end of a movie that loops.
    ///
    /// @param delay the new delay, in delay units, at least 1
    /// @return false before a frame, or for a delay of 0
    [[nodiscard]] bool hold_last(uint16_t delay);

    /// Writes the file.
    ///
    /// The writer keeps the movie, so a later finish after more frames
    /// writes it again with them.
    ///
    /// @param[out] out receives the file's bytes; left unchanged on refusal
    /// @return false before the first frame, or when the file is too large
    [[nodiscard]] bool finish(std::vector<uint8_t>& out);

    /// Returns the frames stored, after merging frames equal to the one before.
    ///
    /// @return the count the file's acTL chunk will hold
    [[nodiscard]] uint32_t frame_count() const noexcept;

    /// Returns the deflated bytes the stored frames hold.
    ///
    /// @return the sum of every stored frame's deflated data
    [[nodiscard]] std::size_t stored_bytes() const noexcept;

    /// Returns why the last call that failed refused its input.
    ///
    /// @return Refusal::none when the last call succeeded
    [[nodiscard]] Refusal last_refusal() const noexcept { return refusal_; }

  private:

    /// One frame as the file will hold it.
    struct StoredFrame {
        uint32_t x{};      ///< left edge of the frame's rectangle
        uint32_t y{};      ///< top edge
        uint32_t width{};  ///< pixels across
        uint32_t height{}; ///< pixels down
        uint16_t delay{};  ///< delay units
        bool over{};       ///< laid over the frame before (blend_op OVER)
        std::vector<uint8_t> deflated;
    };

    /// Deflates a rectangle of `pixels` and stores it as a frame.
    ///
    /// @param pixels the whole frame
    /// @param x left edge of the rectangle
    /// @param y top edge
    /// @param width pixels across
    /// @param height pixels down
    /// @param delay delay units
    /// @return false when zlib could not deflate it
    bool store(
        std::span<const uint8_t> pixels,
        uint32_t x,
        uint32_t y,
        uint32_t width,
        uint32_t height,
        uint16_t delay
    );

    bool started_{};
    uint32_t width_{};
    uint32_t height_{};
    std::vector<Rgb> palette_;
    std::optional<uint8_t> kept_index_{};
    uint16_t delay_units_{};
    uint32_t plays_{};
    std::vector<uint8_t> previous_;
    std::vector<uint8_t> scratch_;
    std::vector<StoredFrame> frames_;
    std::size_t stored_bytes_{};
    Refusal refusal_{};
};

} // namespace oa::formats::apng
