// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// JPEG pictures for Kingdoms terrain and the pictures of units and weapons.
#pragma once

#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

namespace oa::formats::jpeg {

/// Why a picture was refused.
enum class Error : int32_t {
    none = 0,
    /// No bytes were given.
    empty,
    /// The bytes are not a JPEG picture.
    not_jpeg,
    /// The picture is cut short or does not follow the JPEG rules.
    bad,
    /// The picture is larger than the limits.
    too_large,
    /// A palette was given, and it is not 256 colours of red, green, blue.
    bad_palette,
};

/// Largest width or height decode() will draw, in pixels.
///
/// A picture of this size on both sides is 16 megapixels. The terrain
/// pictures are at most 1024 on a side.
inline constexpr uint32_t max_dimension = 4096;

/// Most colour components a drawn picture may have.
inline constexpr uint32_t max_components = 4;

/// Most bytes decode() will allocate for one picture.
inline constexpr uint64_t max_pixel_bytes =
    static_cast<uint64_t>(max_dimension) * max_dimension * max_components;

/// One drawn picture.
///
/// `width` and `height` are the picture's own size. `bytes_per_row` is the
/// bytes of one drawn row. `color_components` is 3 for red, green, blue and
/// 1 for grey, including when the pixels are palette indices. `pixels` holds
/// `height` rows. A one-component picture decoded with a palette comes back
/// as indices into a grey ramp the library builds, not into the caller's palette.
struct Picture {
    /// Width of the picture, in pixels.
    uint32_t width = 0;
    /// Height of the picture, in pixels.
    uint32_t height = 0;
    /// Bytes from one row of `pixels` to the next.
    uint32_t bytes_per_row = 0;
    /// Colour components before a palette is applied: 1 or 3.
    uint32_t color_components = 0;
    /// Drawn rows. Empty when the picture was refused.
    std::vector<uint8_t> pixels{};
};

/// A drawn picture, or the reason it was refused.
struct Decoded {
    /// none when `picture` holds the pixels.
    Error error = Error::none;
    /// The drawn picture. Empty when `error` is not none, except that a picture
    /// larger than the caller's Limits keeps its width and height.
    Picture picture{};
};

/// The largest picture a caller takes, below the decoder's own limits.
struct Limits {
    /// Most pixels on a side.
    uint32_t side = max_dimension;
    /// Most pixels in all.
    uint64_t pixels = static_cast<uint64_t>(max_dimension) * max_dimension;
};

/// Receives the decoder's diagnostics before control returns to the caller.
struct DiagnosticHooks {
    /// Caller data passed back to write.
    void* context{};
    /// Receives a message without a trailing newline, valid until write returns.
    /// A null hook discards it.
    void (*write)(void* context, const char* message) noexcept {};
};

/// Draws one JPEG picture.
///
/// The bytes are the whole file. Nothing is read from disk. The picture is
/// drawn with the fast integer transform, plain upsampling and no block
/// smoothing. An empty palette leaves red, green and blue (or one grey byte).
/// A palette of 768 bytes is 256 colours, red then green then blue, and the
/// picture is drawn as one index per pixel with Floyd-Steinberg dithering.
///
/// @param bytes the whole picture
/// @param palette empty, or 768 bytes of 256 red, green, blue colours
/// @param diagnostic optional destination for library warnings and errors
/// @return the drawn picture, or the reason it was refused
/// @quirk A picture whose claimed width, height or component count is past
///        the limits is refused after the header is read and before it is
///        drawn, so the refusal does not store coefficients. A progressive
///        picture at the 4096 limit may use about 200 MB of coefficient
///        storage while it is drawn. A picture that reads past its last byte
///        starts again at the first byte, and one that does that more than a
///        few times is refused, so a truncated file ends. A marker that asks
///        to skip past the last byte is refused. A palette of any other
///        length than 0 or 768 is refused.
[[nodiscard]] Decoded decode(
    std::span<const uint8_t> bytes,
    std::span<const uint8_t> palette = {},
    DiagnosticHooks diagnostic = {}
);

/// Draws a JPEG picture no larger than the caller takes, as decode() draws it.
///
/// @param bytes the whole picture
/// @param limits the largest picture to draw; a larger one is refused as
///        too_large after its header is read, before any memory is taken for
///        its pixels, and its width and height are given
/// @return the drawn picture, or the reason it was refused
[[nodiscard]] Decoded decode_within(std::span<const uint8_t> bytes, Limits limits);

/// Writes a baseline JPEG picture to an open stream.
///
/// @param[in,out] file binary output stream, left open for the caller
/// @param rgb tightly packed rows of red, green and blue bytes
/// @param width row width in pixels
/// @param height number of rows
/// @param quality requested quality, clamped by the compressor to 1 through 100
/// @return true when the whole picture was written and flushed
[[nodiscard]] bool encode(
    std::FILE* file, std::span<const uint8_t> rgb, uint32_t width, uint32_t height, int quality
) noexcept;

/// Returns a short name for an error.
///
/// @param error the reason a picture was refused, or none
/// @return a stable name: "none", "empty", "not_jpeg", "bad", "too_large" or
///         "bad_palette"
/// @quirk An error outside the named values returns "bad".
[[nodiscard]] const char* error_text(Error error) noexcept;

} // namespace oa::formats::jpeg
