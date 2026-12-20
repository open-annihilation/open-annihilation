// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF colour tables, extension blocks and LZW decoding.
#pragma once

#include <cstddef>
#include <cstdint>
#include <istream>
#include <span>

namespace oa::formats::gif {

inline constexpr uint32_t dictionary_entries = 4096; ///< Maximum twelve-bit code plus one.
inline constexpr uint32_t block_bytes = 255;         ///< Maximum one-byte count.
inline constexpr uint32_t colours = 256;             ///< One entry per possible palette index.

#pragma pack(push, 1)

/// Holds one RGB triple in file order.
struct Colour {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

static_assert(sizeof(Colour) == 0x3);
static_assert(offsetof(Colour, red) == 0x0);
static_assert(offsetof(Colour, green) == 0x1);
static_assert(offsetof(Colour, blue) == 0x2);

/// Holds the logical screen and its global palette.
struct Screen {
    uint8_t signature[3]{};
    uint8_t version[3]{};
    uint16_t width{};
    uint16_t height{};
    uint8_t flags{};
    uint8_t background{};
    uint8_t aspect{};
    Colour palette[colours]{};
};

static_assert(sizeof(Screen) == 0x30d);
static_assert(offsetof(Screen, signature) == 0x0);
static_assert(offsetof(Screen, version) == 0x3);
static_assert(offsetof(Screen, width) == 0x6);
static_assert(offsetof(Screen, height) == 0x8);
static_assert(offsetof(Screen, flags) == 0xa);
static_assert(offsetof(Screen, background) == 0xb);
static_assert(offsetof(Screen, aspect) == 0xc);
static_assert(offsetof(Screen, palette) == 0xd);

/// Locates an image within the screen and holds its optional local palette.
struct Descriptor {
    uint8_t separator{};
    uint16_t left{};
    uint16_t top{};
    uint16_t width{};
    uint16_t height{};
    uint8_t flags{};
    Colour palette[colours]{};
};

static_assert(sizeof(Descriptor) == 0x30a);
static_assert(offsetof(Descriptor, separator) == 0x0);
static_assert(offsetof(Descriptor, left) == 0x1);
static_assert(offsetof(Descriptor, top) == 0x3);
static_assert(offsetof(Descriptor, width) == 0x5);
static_assert(offsetof(Descriptor, height) == 0x7);
static_assert(offsetof(Descriptor, flags) == 0x9);
static_assert(offsetof(Descriptor, palette) == 0xa);

/// Sets disposal, delay in hundredths of a second and transparency.
struct Control {
    uint8_t introducer{};
    uint8_t label{};
    uint8_t size{};
    uint8_t flags{};
    uint16_t delay{};
    uint8_t transparent{};
};

static_assert(sizeof(Control) == 0x7);
static_assert(offsetof(Control, introducer) == 0x0);
static_assert(offsetof(Control, label) == 0x1);
static_assert(offsetof(Control, size) == 0x2);
static_assert(offsetof(Control, flags) == 0x3);
static_assert(offsetof(Control, delay) == 0x4);
static_assert(offsetof(Control, transparent) == 0x6);

/// Describes a plain text grid and its counted blocks.
struct Text {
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
    uint32_t payload{};
    uint8_t terminator{};
};

static_assert(sizeof(Text) == 0x14);
static_assert(offsetof(Text, introducer) == 0x0);
static_assert(offsetof(Text, label) == 0x1);
static_assert(offsetof(Text, size) == 0x2);
static_assert(offsetof(Text, left) == 0x3);
static_assert(offsetof(Text, top) == 0x5);
static_assert(offsetof(Text, width) == 0x7);
static_assert(offsetof(Text, height) == 0x9);
static_assert(offsetof(Text, cell_width) == 0xb);
static_assert(offsetof(Text, cell_height) == 0xc);
static_assert(offsetof(Text, foreground) == 0xd);
static_assert(offsetof(Text, background) == 0xe);
static_assert(offsetof(Text, payload) == 0xf);
static_assert(offsetof(Text, terminator) == 0x13);

/// Holds the comment blocks.
struct Comment {
    uint8_t introducer{};
    uint8_t label{};
    uint32_t payload{};
    uint8_t terminator{};
};

static_assert(sizeof(Comment) == 0x7);
static_assert(offsetof(Comment, introducer) == 0x0);
static_assert(offsetof(Comment, label) == 0x1);
static_assert(offsetof(Comment, payload) == 0x2);
static_assert(offsetof(Comment, terminator) == 0x6);

/// Identifies an application and its data blocks.
struct Application {
    uint8_t introducer{};
    uint8_t label{};
    uint8_t size{};
    uint8_t identifier[8]{};
    uint8_t authentication[3]{};
    uint32_t payload{};
    uint8_t terminator{};
};

static_assert(sizeof(Application) == 0x13);
static_assert(offsetof(Application, introducer) == 0x0);
static_assert(offsetof(Application, label) == 0x1);
static_assert(offsetof(Application, size) == 0x2);
static_assert(offsetof(Application, identifier) == 0x3);
static_assert(offsetof(Application, authentication) == 0xb);
static_assert(offsetof(Application, payload) == 0xe);
static_assert(offsetof(Application, terminator) == 0x12);

/// Names a full screen of packed samples and its delay in hundredths of a second.
struct Frame {
    uint32_t height{};
    uint32_t width{};
    uint32_t samples{};
    uint32_t delay{};
};

static_assert(sizeof(Frame) == 0x10);
static_assert(offsetof(Frame, height) == 0x0);
static_assert(offsetof(Frame, width) == 0x4);
static_assert(offsetof(Frame, samples) == 0x8);
static_assert(offsetof(Frame, delay) == 0xc);

/// Keeps a dictionary, an expansion stack and the bit window across successive symbols.
/// The stack top is a byte reference relative to this record.
struct Lzw {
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
    int32_t prefix[dictionary_entries]{};
    int32_t suffix[dictionary_entries]{};
    int32_t stack[dictionary_entries * 2]{};
    uint32_t top{};
    uint8_t buffer[280]{};
    int32_t cursor{};
    int32_t held{};
    uint32_t ended{};
    uint32_t size{};
};

static_assert(sizeof(Lzw) == 0x10151);
static_assert(offsetof(Lzw, block_end) == 0x0);
static_assert(offsetof(Lzw, first_call) == 0x1);
static_assert(offsetof(Lzw, width) == 0x5);
static_assert(offsetof(Lzw, minimum) == 0x9);
static_assert(offsetof(Lzw, next_code) == 0xd);
static_assert(offsetof(Lzw, limit) == 0x11);
static_assert(offsetof(Lzw, first) == 0x15);
static_assert(offsetof(Lzw, old) == 0x19);
static_assert(offsetof(Lzw, clear) == 0x1d);
static_assert(offsetof(Lzw, end) == 0x21);
static_assert(offsetof(Lzw, prefix) == 0x25);
static_assert(offsetof(Lzw, suffix) == 0x4025);
static_assert(offsetof(Lzw, stack) == 0x8025);
static_assert(offsetof(Lzw, top) == 0x10025);
static_assert(offsetof(Lzw, buffer) == 0x10029);
static_assert(offsetof(Lzw, cursor) == 0x10141);
static_assert(offsetof(Lzw, held) == 0x10145);
static_assert(offsetof(Lzw, ended) == 0x10149);
static_assert(offsetof(Lzw, size) == 0x1014d);

#pragma pack(pop)

/// The caller's block store. Zero denotes no block.
struct Blocks {
    void* user{};
    /// Allocates a block and gives it a 32-bit reference.
    uint32_t (*allocate)(void* user, std::size_t size){};
    /// Releases a block, or zero.
    void (*release)(void* user, uint32_t block){};
    /// Resolves a live reference to its whole block.
    std::span<uint8_t> (*bytes)(void* user, uint32_t block){};
};

/// A range of frame records in a Blocks store. End and limit are byte
/// references relative to the same block as begin.
struct Frames {
    uint32_t begin{};
    uint32_t end{};
    uint32_t limit{};
};

/// Packs one colour into the caller's sample format.
using PackSample = uint16_t (*)(uint8_t red, uint8_t green, uint8_t blue, bool opaque);

/// Counts complete frames in a range.
/// @param frames frame range
/// @return number of live frames
[[nodiscard]] uint32_t frame_count(const Frames& frames) noexcept;

/// Fetches a frame from a live range.
/// @param blocks owner of the frame range
/// @param frames frame range
/// @param position zero-based frame number
/// @return the frame by value
[[nodiscard]] Frame frame_at(Blocks blocks, const Frames& frames, uint32_t position);

/// Reads a GIF through its trailer, appending each decoded image.
/// @param[in,out] state decoder for the picture
/// @param[in,out] frames frame range the images are appended to
/// @param blocks storage for frames and extensions
/// @param[in,out] input stream at the signature
/// @param pack packs one colour into the caller's sample format
/// @param max_total_bytes most bytes all frames of the picture may take
/// @return true on reaching the trailer
/// @quirk Only the control flags reset between images. The delay carries over.
[[nodiscard]] bool read_gif(
    Lzw& state,
    Frames& frames,
    Blocks blocks,
    std::istream& input,
    PackSample pack,
    uint64_t max_total_bytes
);

/// Reads the signature, logical screen and optional global palette.
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool read_screen(std::istream& input, Screen& record);

/// Reads the image rectangle and optional local palette after the separator.
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool read_descriptor(std::istream& input, Descriptor& record);

/// Reads the graphic control fields, leaving the block terminator unread.
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool read_control(std::istream& input, Control& record);

/// Reads a plain text grid and its data.
/// @param blocks owner of the returned payload
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool read_text(Blocks blocks, std::istream& input, Text& record);

/// Reads the application identifier, code and data.
/// @param blocks owner of the returned payload
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
/// @quirk A missing payload counts as success.
[[nodiscard]] bool read_application(Blocks blocks, std::istream& input, Application& record);

/// Reads the comment blocks.
/// @param blocks owner of the returned payload
/// @param[in,out] input stream positioned at the first field
/// @param[in,out] record destination, preserving fields outside the block
/// @return true on a complete read
[[nodiscard]] bool read_comment(Blocks blocks, std::istream& input, Comment& record);

/// Gathers size-prefixed blocks through the terminating zero.
/// @param blocks owner of the returned block
/// @param[in,out] input stream at the first count
/// @return the block reference, or zero on a short read
[[nodiscard]] uint32_t read_subblocks(Blocks blocks, std::istream& input);

/// Composes one image, appends its frame and consumes one further symbol.
/// @param[in,out] state decoder for the current image
/// @param[in,out] frames destination frame range
/// @param blocks owner of the frames and pixels
/// @param[in,out] input stream at the minimum code size
/// @param palette selected local or global colour table
/// @param descriptor rectangle and interlace flag
/// @param screen frame dimensions and background index
/// @param control disposal, transparency and delay
/// @param pack packs one colour into the caller's sample format
/// @param max_total_bytes most bytes all frames of the picture may take
/// @return true when a frame was appended, including a partially decoded frame
/// @quirk An interlace pass starting below the image ends all remaining passes.
[[nodiscard]] bool decode_image(
    Lzw& state,
    Frames& frames,
    Blocks blocks,
    std::istream& input,
    std::span<const Colour, colours> palette,
    const Descriptor& descriptor,
    const Screen& screen,
    const Control& control,
    PackSample pack,
    uint64_t max_total_bytes
);

/// Prepares the dictionary and bit reader for one image.
/// @param[in,out] state decoder to restart
/// @param minimum initial symbol size in bits, at most twelve
/// @quirk Suffix entries above the initial alphabet survive until the next clear code.
void init_lzw(Lzw& state, uint32_t minimum) noexcept;

/// Expands the next symbol, exhausting the stack before fetching another code.
/// @param[in,out] state decoder for the current image
/// @param[in,out] input stream of counted data blocks
/// @return a palette index, -1 on failure or -2 at end of information
[[nodiscard]] int32_t decode_lzw(Lzw& state, std::istream& input);

/// Reads a counted data block into a caller's buffer.
/// @param[in,out] state decoder whose block flag clears for nonempty blocks
/// @param[in,out] input stream at the size byte
/// @param[out] bytes destination with room for the largest block
/// @return byte count, or -1 for an empty block or short read
[[nodiscard]] int32_t
read_counted_block(Lzw& state, std::istream& input, std::span<uint8_t, block_bytes> bytes);

/// Reads a code least significant bit first, carrying two bytes across a refill.
/// @param[in,out] state bit window and cursor
/// @param[in,out] input stream of data blocks
/// @param width number of bits in the code
/// @return the code, or -1 if the window is exhausted
/// @quirk An empty block refills the window with a count of 255.
[[nodiscard]] int32_t read_bits(Lzw& state, std::istream& input, uint32_t width);

} // namespace oa::formats::gif
