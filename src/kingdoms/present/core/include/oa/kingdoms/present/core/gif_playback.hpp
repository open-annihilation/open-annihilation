// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frame playback. The file itself is read by oa/formats/gif.hpp.
#pragma once

#include "oa/formats/gif.hpp"
#include "oa/kingdoms/core/ui.h"

#include <cstdint>
#include <istream>

namespace oa::kingdoms::present::core {

class ImageBuffers;

using GifFrame = formats::gif::Frame;
using GifLzw = formats::gif::Lzw;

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
