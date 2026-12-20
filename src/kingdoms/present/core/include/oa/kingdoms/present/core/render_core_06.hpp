// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frame playback. The file itself is read by oa/formats/gif.hpp.
#pragma once

#include "oa/formats/gif.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/platform/clock.hpp"

#include <cstdint>
#include <istream>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

class ImageBuffers;

/// Lists the GIF routines without bodies.
/// @return an empty span
[[nodiscard]] std::span<const std::string_view> pending_render_core_06() noexcept;

using GifColour = formats::gif::Colour;
using GifScreen = formats::gif::Screen;
using GifDescriptor = formats::gif::Descriptor;
using GifControl = formats::gif::Control;
using GifText = formats::gif::Text;
using GifComment = formats::gif::Comment;
using GifApplication = formats::gif::Application;
using GifFrame = formats::gif::Frame;
using GifLzw = formats::gif::Lzw;

inline constexpr uint32_t gif_dictionary_entries = formats::gif::dictionary_entries;
inline constexpr uint32_t gif_block_bytes = formats::gif::block_bytes;
inline constexpr uint32_t gif_colours = formats::gif::colours;

#pragma pack(push, 1)

/// Owns a range of frame records in ImageBuffers. End and limit are byte references
/// relative to the same block as begin.
struct Giffile {
    oa_ref32 calls{};
    uint32_t index{};
    uint8_t allocator{};
    uint8_t padding[3]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 limit{};
    GifLzw decoder{};
    uint32_t stamp{};

    /// Drops all frames, their storage and the GIF operations.
    /// @param[in,out] buffers storage for the frame range and samples
    /// @param gif_calls GIF operations during cleanup
    /// @param file_calls base operations after cleanup
    void destroy(ImageBuffers& buffers, oa_ref32 gif_calls, oa_ref32 file_calls);

    /// Releases each pixel block and rewinds playback, keeping the frame storage.
    /// @param[in,out] buffers storage for the frame range and samples
    void clear(ImageBuffers& buffers);

    /// Advances once when elapsed milliseconds strictly exceed the current delay.
    /// @param buffers owner of the frame range
    /// @param read_clock counter source sampled again after advancing, required for animation
    /// @return true if the displayed frame changed
    [[nodiscard]] bool step_frame(
        const ImageBuffers& buffers, platform::ClockReading (*read_clock)() = platform::host_clock
    );

    /// Fetches a frame from the live range.
    /// @param buffers owner of the frame range
    /// @param position zero-based frame number
    /// @return the frame by value
    [[nodiscard]] GifFrame frame(const ImageBuffers& buffers, uint32_t position) const;

    /// Counts complete frames available for playback.
    /// @return number of live frames
    [[nodiscard]] uint32_t count() const noexcept;
};

OA_ASSERT_SIZE(Giffile, 0x1016d);
OA_ASSERT_OFFSET(Giffile, calls, 0x0);
OA_ASSERT_OFFSET(Giffile, index, 0x4);
OA_ASSERT_OFFSET(Giffile, allocator, 0x8);
OA_ASSERT_OFFSET(Giffile, padding, 0x9);
OA_ASSERT_OFFSET(Giffile, begin, 0xc);
OA_ASSERT_OFFSET(Giffile, end, 0x10);
OA_ASSERT_OFFSET(Giffile, limit, 0x14);
OA_ASSERT_OFFSET(Giffile, decoder, 0x18);
OA_ASSERT_OFFSET(Giffile, stamp, 0x10169);

#pragma pack(pop)

namespace imagefile {
/// Consumes a counted path when the base picture reader cannot load it.
/// @param[in,out] buffers owner of the path
/// @param path file name passed by value
/// @return false on every path
[[nodiscard]] bool release(ImageBuffers& buffers, KingdomsStringObject path);

/// Starts an empty GIF with a fresh clock and decoder.
/// @param[out] file storage for the new picture
/// @param gif_calls GIF operations
/// @return the new picture
Giffile* construct(Giffile& file, oa_ref32 gif_calls) noexcept;
} // namespace imagefile

/// Reads a GIF through its trailer, appending each decoded image.
/// @param[in,out] file picture and playback state
/// @param[in,out] buffers storage for frames and extensions
/// @param[in,out] input stream at the signature
/// @return true on reaching the trailer
[[nodiscard]] bool render_read_gif(Giffile& file, ImageBuffers& buffers, std::istream& input);

} // namespace oa::kingdoms::present::core
