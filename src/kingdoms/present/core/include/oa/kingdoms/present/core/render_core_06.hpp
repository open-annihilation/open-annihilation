// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF colour tables, frame playback and LZW decoding.
#pragma once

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

inline constexpr uint32_t gif_dictionary_entries = 4096; ///< Maximum twelve-bit code plus one.
inline constexpr uint32_t gif_block_bytes = 255;         ///< Maximum one-byte count.
inline constexpr uint32_t gif_colours = 256;             ///< One entry per possible palette index.

#pragma pack(push, 1)

/// Holds one RGB triple in file order.
struct GifColour {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

OA_ASSERT_SIZE(GifColour, 0x3);
OA_ASSERT_OFFSET(GifColour, red, 0x0);
OA_ASSERT_OFFSET(GifColour, green, 0x1);
OA_ASSERT_OFFSET(GifColour, blue, 0x2);

/// Holds the logical screen and its global palette.
struct GifScreen {
    uint8_t signature[3]{};
    uint8_t version[3]{};
    uint16_t width{};
    uint16_t height{};
    uint8_t flags{};
    uint8_t background{};
    uint8_t aspect{};
    GifColour palette[gif_colours]{};
};

OA_ASSERT_SIZE(GifScreen, 0x30d);
OA_ASSERT_OFFSET(GifScreen, signature, 0x0);
OA_ASSERT_OFFSET(GifScreen, version, 0x3);
OA_ASSERT_OFFSET(GifScreen, width, 0x6);
OA_ASSERT_OFFSET(GifScreen, height, 0x8);
OA_ASSERT_OFFSET(GifScreen, flags, 0xa);
OA_ASSERT_OFFSET(GifScreen, background, 0xb);
OA_ASSERT_OFFSET(GifScreen, aspect, 0xc);
OA_ASSERT_OFFSET(GifScreen, palette, 0xd);

/// Locates an image within the screen and holds its optional local palette.
struct GifDescriptor {
    uint8_t separator{};
    uint16_t left{};
    uint16_t top{};
    uint16_t width{};
    uint16_t height{};
    uint8_t flags{};
    GifColour palette[gif_colours]{};
};

OA_ASSERT_SIZE(GifDescriptor, 0x30a);
OA_ASSERT_OFFSET(GifDescriptor, separator, 0x0);
OA_ASSERT_OFFSET(GifDescriptor, left, 0x1);
OA_ASSERT_OFFSET(GifDescriptor, top, 0x3);
OA_ASSERT_OFFSET(GifDescriptor, width, 0x5);
OA_ASSERT_OFFSET(GifDescriptor, height, 0x7);
OA_ASSERT_OFFSET(GifDescriptor, flags, 0x9);
OA_ASSERT_OFFSET(GifDescriptor, palette, 0xa);

/// Sets disposal, delay in hundredths of a second and transparency.
struct GifControl {
    uint8_t introducer{};
    uint8_t label{};
    uint8_t size{};
    uint8_t flags{};
    uint16_t delay{};
    uint8_t transparent{};
};

OA_ASSERT_SIZE(GifControl, 0x7);
OA_ASSERT_OFFSET(GifControl, introducer, 0x0);
OA_ASSERT_OFFSET(GifControl, label, 0x1);
OA_ASSERT_OFFSET(GifControl, size, 0x2);
OA_ASSERT_OFFSET(GifControl, flags, 0x3);
OA_ASSERT_OFFSET(GifControl, delay, 0x4);
OA_ASSERT_OFFSET(GifControl, transparent, 0x6);

/// Describes a plain text grid and its counted blocks.
struct GifText {
    uint8_t introducer{};
    uint8_t label{};
    uint8_t size{};
    uint16_t left{};
    uint16_t top{};
    uint16_t width{};
    uint16_t height{};
    uint8_t cell_width{};
    uint8_t cell_height{};
    uint8_t foreground{};
    uint8_t background{};
    oa_ref32 payload{};
    uint8_t terminator{};
};

OA_ASSERT_SIZE(GifText, 0x14);
OA_ASSERT_OFFSET(GifText, introducer, 0x0);
OA_ASSERT_OFFSET(GifText, label, 0x1);
OA_ASSERT_OFFSET(GifText, size, 0x2);
OA_ASSERT_OFFSET(GifText, left, 0x3);
OA_ASSERT_OFFSET(GifText, top, 0x5);
OA_ASSERT_OFFSET(GifText, width, 0x7);
OA_ASSERT_OFFSET(GifText, height, 0x9);
OA_ASSERT_OFFSET(GifText, cell_width, 0xb);
OA_ASSERT_OFFSET(GifText, cell_height, 0xc);
OA_ASSERT_OFFSET(GifText, foreground, 0xd);
OA_ASSERT_OFFSET(GifText, background, 0xe);
OA_ASSERT_OFFSET(GifText, payload, 0xf);
OA_ASSERT_OFFSET(GifText, terminator, 0x13);

/// Holds the comment blocks.
struct GifComment {
    uint8_t introducer{};
    uint8_t label{};
    oa_ref32 payload{};
    uint8_t terminator{};
};

OA_ASSERT_SIZE(GifComment, 0x7);
OA_ASSERT_OFFSET(GifComment, introducer, 0x0);
OA_ASSERT_OFFSET(GifComment, label, 0x1);
OA_ASSERT_OFFSET(GifComment, payload, 0x2);
OA_ASSERT_OFFSET(GifComment, terminator, 0x6);

/// Identifies an application and its data blocks.
struct GifApplication {
    uint8_t introducer{};
    uint8_t label{};
    uint8_t size{};
    uint8_t identifier[8]{};
    uint8_t authentication[3]{};
    oa_ref32 payload{};
    uint8_t terminator{};
};

OA_ASSERT_SIZE(GifApplication, 0x13);
OA_ASSERT_OFFSET(GifApplication, introducer, 0x0);
OA_ASSERT_OFFSET(GifApplication, label, 0x1);
OA_ASSERT_OFFSET(GifApplication, size, 0x2);
OA_ASSERT_OFFSET(GifApplication, identifier, 0x3);
OA_ASSERT_OFFSET(GifApplication, authentication, 0xb);
OA_ASSERT_OFFSET(GifApplication, payload, 0xe);
OA_ASSERT_OFFSET(GifApplication, terminator, 0x12);

/// Names a full screen of packed samples and its delay in hundredths of a second.
struct GifFrame {
    uint32_t height{};
    uint32_t width{};
    oa_ref32 samples{};
    uint32_t delay{};
};

OA_ASSERT_SIZE(GifFrame, 0x10);
OA_ASSERT_OFFSET(GifFrame, height, 0x0);
OA_ASSERT_OFFSET(GifFrame, width, 0x4);
OA_ASSERT_OFFSET(GifFrame, samples, 0x8);
OA_ASSERT_OFFSET(GifFrame, delay, 0xc);

/// Keeps a dictionary, an expansion stack and the bit window across successive symbols.
/// The stack top is a byte reference relative to this record.
struct GifLzw {
    uint8_t block_end{};
    uint32_t first_call{};
    uint32_t width{};
    uint32_t minimum{};
    uint32_t next_code{};
    uint32_t limit{};
    int32_t first{};
    int32_t old{};
    int32_t clear{};
    int32_t end{};
    int32_t prefix[gif_dictionary_entries]{};
    int32_t suffix[gif_dictionary_entries]{};
    int32_t stack[gif_dictionary_entries * 2]{};
    oa_ref32 top{};
    uint8_t buffer[280]{};
    int32_t cursor{};
    int32_t held{};
    uint32_t ended{};
    uint32_t size{};
};

OA_ASSERT_SIZE(GifLzw, 0x10151);
OA_ASSERT_OFFSET(GifLzw, block_end, 0x0);
OA_ASSERT_OFFSET(GifLzw, first_call, 0x1);
OA_ASSERT_OFFSET(GifLzw, width, 0x5);
OA_ASSERT_OFFSET(GifLzw, minimum, 0x9);
OA_ASSERT_OFFSET(GifLzw, next_code, 0xd);
OA_ASSERT_OFFSET(GifLzw, limit, 0x11);
OA_ASSERT_OFFSET(GifLzw, first, 0x15);
OA_ASSERT_OFFSET(GifLzw, old, 0x19);
OA_ASSERT_OFFSET(GifLzw, clear, 0x1d);
OA_ASSERT_OFFSET(GifLzw, end, 0x21);
OA_ASSERT_OFFSET(GifLzw, prefix, 0x25);
OA_ASSERT_OFFSET(GifLzw, suffix, 0x4025);
OA_ASSERT_OFFSET(GifLzw, stack, 0x8025);
OA_ASSERT_OFFSET(GifLzw, top, 0x10025);
OA_ASSERT_OFFSET(GifLzw, buffer, 0x10029);
OA_ASSERT_OFFSET(GifLzw, cursor, 0x10141);
OA_ASSERT_OFFSET(GifLzw, held, 0x10145);
OA_ASSERT_OFFSET(GifLzw, ended, 0x10149);
OA_ASSERT_OFFSET(GifLzw, size, 0x1014d);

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
/// @quirk Only the control flags reset between images. The delay carries over.
[[nodiscard]] bool render_read_gif(Giffile& file, ImageBuffers& buffers, std::istream& input);

/// Reads the signature, logical screen and optional global palette.
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool render_read_gif_screen(std::istream& input, GifScreen& record);

/// Reads the image rectangle and optional local palette after the separator.
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool render_read_gif_descriptor(std::istream& input, GifDescriptor& record);

/// Reads the graphic control fields, leaving the block terminator unread.
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool render_read_gif_control(std::istream& input, GifControl& record);

/// Reads a plain text grid and its data.
/// @param[in,out] buffers owner of the returned payload
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool
render_read_gif_text(ImageBuffers& buffers, std::istream& input, GifText& record);

/// Reads the application identifier, code and data.
/// @param[in,out] buffers owner of the returned payload
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
/// @quirk A missing payload counts as success.
[[nodiscard]] bool
render_read_gif_application(ImageBuffers& buffers, std::istream& input, GifApplication& record);

/// Reads the comment blocks.
/// @param[in,out] buffers owner of the returned payload
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool
render_read_gif_comment(ImageBuffers& buffers, std::istream& input, GifComment& record);

/// Gathers size-prefixed blocks through the terminating zero.
/// @param[in,out] buffers owner of the returned block
/// @param[in,out] input stream at the first count
/// @return the block reference, or zero on a short read
[[nodiscard]] oa_ref32 render_read_gif_subblocks(ImageBuffers& buffers, std::istream& input);

/// Composes one image, appends its frame and consumes one further symbol.
/// @param[in,out] file destination and dictionary
/// @param[in,out] buffers owner of the frames and pixels
/// @param[in,out] input stream at the minimum code size
/// @param palette selected local or global colour table
/// @param descriptor rectangle and interlace flag
/// @param screen frame dimensions and background index
/// @param control disposal, transparency and delay
/// @return true when a frame was appended, including a partially decoded frame
/// @quirk An interlace pass starting below the image ends all remaining passes.
[[nodiscard]] bool render_decode_gif_image(
    Giffile& file,
    ImageBuffers& buffers,
    std::istream& input,
    std::span<const GifColour, gif_colours> palette,
    const GifDescriptor& descriptor,
    const GifScreen& screen,
    const GifControl& control
);

/// Prepares the dictionary and bit reader for one image.
/// @param[in,out] state decoder to restart
/// @param minimum initial symbol size in bits, at most twelve
/// @quirk Suffix entries above the initial alphabet survive until the next clear code.
void render_init_lzw(GifLzw& state, uint32_t minimum) noexcept;

/// Expands the next symbol, exhausting the stack before fetching another code.
/// @param[in,out] state decoder for the current image
/// @param[in,out] input stream of counted data blocks
/// @return a palette index, -1 on failure or -2 at end of information
[[nodiscard]] int32_t render_decode_lzw(GifLzw& state, std::istream& input);

/// Reads a counted data block into a caller's buffer.
/// @param[in,out] state decoder whose block flag clears for nonempty blocks
/// @param[in,out] input stream at the size byte
/// @param[out] bytes destination with room for the largest block
/// @return byte count, or -1 for an empty block or short read
[[nodiscard]] int32_t render_read_counted_block(
    GifLzw& state, std::istream& input, std::span<uint8_t, gif_block_bytes> bytes
);

/// Reads a code least significant bit first, carrying two bytes across a refill.
/// @param[in,out] state bit window and cursor
/// @param[in,out] input stream of data blocks
/// @param width number of bits in the code
/// @return the code, or -1 if the window is exhausted
/// @quirk An empty block refills the window with a count of 255.
[[nodiscard]] int32_t render_read_gif_bits(GifLzw& state, std::istream& input, uint32_t width);

} // namespace oa::kingdoms::present::core
