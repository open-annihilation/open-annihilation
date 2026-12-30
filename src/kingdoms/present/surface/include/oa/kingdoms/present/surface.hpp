// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 16-bit picture a Kingdoms frame is drawn into.
#pragma once

#include <cstdint>
#include <vector>

namespace oa::kingdoms::present::surface {

/// A 16-bit frame. Each sample is one pixel. Rows are `stride` samples apart.
///
/// The clip rectangle is remembered for the caller. Drawing does not read it;
/// a draw is given the rectangle it should paint.
class Frame {
  public:

    /// Creates a frame of `width` by `height` pixels, with one row packed against the next.
    ///
    /// The clip rectangle is the whole frame. Samples start at 0.
    ///
    /// @param width width in pixels
    /// @param height height in pixels
    explicit Frame(int32_t width, int32_t height);

    /// Creates a frame whose rows are `stride` samples apart.
    ///
    /// The clip rectangle is the whole frame. Samples start at 0. A stride
    /// smaller than the width makes successive rows overlap.
    ///
    /// @param width width in pixels
    /// @param height height in pixels
    /// @param stride samples from one row to the next
    Frame(int32_t width, int32_t height, int32_t stride);

    /// Stores the clip rectangle. The values are kept as given.
    ///
    /// @param left left edge in pixels
    /// @param top top edge in pixels
    /// @param right right edge in pixels
    /// @param bottom bottom edge in pixels
    void set_clip(int32_t left, int32_t top, int32_t right, int32_t bottom);

    /// Restores the entire surface after drawing a clipped playfield.
    void render_apply_surface_extent();

    /// Fills the frame from an 0x00RRGGBB colour, packed as 5 red, 6 green and 5 blue bits.
    ///
    /// Whole groups of four samples are painted. A tail of one, two or three
    /// samples at the end of the buffer is left as it was.
    ///
    /// @param colour red in bits 16 to 23, green in bits 8 to 15, blue in bits 0 to 7
    void fill(uint32_t colour);

    /// @return width in pixels
    [[nodiscard]] int32_t width() const noexcept;

    /// @return height in pixels
    [[nodiscard]] int32_t height() const noexcept;

    /// @return samples from one row to the next
    [[nodiscard]] int32_t stride() const noexcept;

    /// @return the samples, row by row
    [[nodiscard]] uint16_t* pixels() noexcept;

    /// @return the samples, row by row
    [[nodiscard]] const uint16_t* pixels() const noexcept;

    /// @return how many samples the buffer holds
    [[nodiscard]] int32_t pixel_count() const noexcept;

    /// @return the stored clip left edge, in pixels
    [[nodiscard]] int32_t clip_left() const noexcept;

    /// @return the stored clip top edge, in pixels
    [[nodiscard]] int32_t clip_top() const noexcept;

    /// @return the stored clip right edge, in pixels
    [[nodiscard]] int32_t clip_right() const noexcept;

    /// @return the stored clip bottom edge, in pixels
    [[nodiscard]] int32_t clip_bottom() const noexcept;

  private:

    int32_t width_{};
    int32_t height_{};
    int32_t stride_{};
    int32_t clip_left_{};
    int32_t clip_top_{};
    int32_t clip_right_{};
    int32_t clip_bottom_{};
    std::vector<uint16_t> pixels_;
};

} // namespace oa::kingdoms::present::surface
