// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The software cursor, locked frames, wide pixel transfers and texture levels.
#pragma once

#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/core/render_core_15.hpp"
#include "oa/present/drawing/cursor.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists the frame operations without bodies.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_18() noexcept;

#pragma pack(push, 1)

/// The display, blend settings and cursor state occupy the full frame tail.
static_assert(sizeof(KingdomsSoftwareBackend) - sizeof(KingdomsDrawPrefix) == 512);

/// Describes the range and aspect supplied to the texture size query.
struct TextureLevels {
    int32_t first{};
    int32_t last{};
    int32_t aspect{};
    int32_t format{};
};

OA_ASSERT_SIZE(TextureLevels, 16);
OA_ASSERT_OFFSET(TextureLevels, first, 0);
OA_ASSERT_OFFSET(TextureLevels, last, 4);
OA_ASSERT_OFFSET(TextureLevels, aspect, 8);
OA_ASSERT_OFFSET(TextureLevels, format, 12);

/// Keeps the top picture followed by its successively smaller levels.
struct TextureMetrics {
    oa_ref32 link{};
    oa_ref32 owner{};
    int32_t format{};
    int32_t width{};
    int32_t height{};
    uint32_t tag{};
    TextureLevels levels{};
    oa_ref32 pixels{};
    uint8_t owns_pixels{};
    int32_t bytes{};
    int32_t aligned_bytes{};
    int32_t placement{};
    uint32_t reserved_after_placement{};
    float u{};
    float v{};
    int32_t bytes_per_pixel{};
};

OA_ASSERT_SIZE(TextureMetrics, 0x49);
OA_ASSERT_OFFSET(TextureMetrics, link, 0);
OA_ASSERT_OFFSET(TextureMetrics, owner, 4);
OA_ASSERT_OFFSET(TextureMetrics, format, 8);
OA_ASSERT_OFFSET(TextureMetrics, width, 12);
OA_ASSERT_OFFSET(TextureMetrics, height, 16);
OA_ASSERT_OFFSET(TextureMetrics, tag, 20);
OA_ASSERT_OFFSET(TextureMetrics, levels, 24);
OA_ASSERT_OFFSET(TextureMetrics, pixels, 40);
OA_ASSERT_OFFSET(TextureMetrics, owns_pixels, 44);
OA_ASSERT_OFFSET(TextureMetrics, bytes, 45);
OA_ASSERT_OFFSET(TextureMetrics, aligned_bytes, 49);
OA_ASSERT_OFFSET(TextureMetrics, placement, 53);
OA_ASSERT_OFFSET(TextureMetrics, reserved_after_placement, 57);
OA_ASSERT_OFFSET(TextureMetrics, u, 61);
OA_ASSERT_OFFSET(TextureMetrics, v, 65);
OA_ASSERT_OFFSET(TextureMetrics, bytes_per_pixel, 69);

/// Holds the texture alignment and size operation of the current device.
struct TextureDevice {
    uint8_t before_alignment[72]{};
    int32_t alignment{};
    uint8_t before_measure[304]{};
    oa_ref32 measure{};
};

OA_ASSERT_SIZE(TextureDevice, 0x180);
OA_ASSERT_OFFSET(TextureDevice, before_alignment, 0);
OA_ASSERT_OFFSET(TextureDevice, alignment, 72);
OA_ASSERT_OFFSET(TextureDevice, before_measure, 76);
OA_ASSERT_OFFSET(TextureDevice, measure, 380);

#pragma pack(pop)

/// Supplies display services. Each missing operation ends the program when needed.
struct FrameHooks {
    void* context{};
    /// Resolves a live pixel reference, including the first row of a bottom-up image.
    uint8_t* (*pixels)(void*, oa_ref32){};
    /// Locks the whole surface with no event. Fills the descriptor and returns signed status.
    int32_t (*lock)(void*, oa_ref32 surface, SurfaceDescription&, uint32_t flags){};
    /// Releases the whole surface. The result is ignored.
    void (*unlock)(void*, oa_ref32 surface){};
};

/// Supplies the required texture size query.
struct TextureHooks {
    void* context{};
    /// Returns the signed byte count for the device operation, level mask and level description.
    int32_t (*measure)(void*, oa_ref32 operation, uint32_t mask, TextureLevels levels){};
};

/// One 16-bit sample of a frame or a cursor plane as its two bytes, low byte
/// first. A frame's rows may start at any address.
struct FrameSample {
    uint8_t bytes[2]{};
};

/// Describes a frame or cursor buffer for the shared cursor drawing.
///
/// @param pixels first row
/// @param pitch samples from one row to the next
/// @param width samples drawn or kept in a row
/// @param height rows
/// @return the plane
[[nodiscard]] oa::present::drawing::Plane<FrameSample>
frame_plane(uint8_t* pixels, int32_t pitch, int32_t width, int32_t height) noexcept;

/// Tells whether any column of a cursor lies on the frame.
///
/// @param x left edge of the cursor in pixels
/// @param width cursor width in pixels
/// @param right exclusive right limit of the frame in pixels
/// @return true when a column does, whichever rows the cursor covers
/// @quirk A cursor above or below the frame still counts: its background is
/// marked saved, and its pixels are looked up, with no visible rows.
[[nodiscard]] bool cursor_reaches_columns(int32_t x, int32_t width, int32_t right) noexcept;

/// The extent a cursor is drawn at: its size by its scale, truncated.
struct CursorExtent {
    int32_t width{};
    int32_t height{};
};

/// Scales a cursor shape's size.
///
/// @param cursor the shape, with its two scales as bit patterns
/// @return the drawn width and height in pixels
[[nodiscard]] CursorExtent drawn_extent(const CursorShape& cursor) noexcept;

/// Copies one row of samples for the pixels kept under the cursor: two
/// samples at a time from the front, then a last odd one.
///
/// @param[out] out the row written
/// @param in the row read
/// @param width samples in the row
/// @quirk Rows that overlap keep that order: a pair is read whole before it
/// is written.
void copy_sample_pairs(FrameSample* out, const FrameSample* in, int32_t width) noexcept;

/// Writes one sample of the cached cursor, whose black samples are clear.
///
/// @param[out] out the frame's sample
/// @param in the cursor's sample; zero leaves the frame as it is
void put_cached_sample(FrameSample* out, FrameSample in) noexcept;

/// Writes one sample of the cursor's own picture, whose samples carry an
/// opaque bit.
///
/// @param[out] out the frame's sample
/// @param in the picture's sample; without bit 15 it leaves the frame as it is
void put_opaque_sample(FrameSample* out, FrameSample in) noexcept;

/// Gets the display pixels or the cached frame.
///
/// @param backend active surface and cached frame
/// @param request nonzero to lock an active display surface
/// @param[out] pixels first row reference, unchanged on failure
/// @param[out] pitch row stride in pixels, unchanged on failure
/// @param hooks display operations
/// @return one on success or zero on lock failure
[[nodiscard]] uint8_t render_lock_or_cached_bits(
    const KingdomsSoftwareBackend& backend,
    uint8_t request,
    oa_ref32& pixels,
    int32_t& pitch,
    const FrameHooks& hooks
);

/// Releases a requested lock when the display surface is active.
///
/// @param backend active surface
/// @param request nonzero for a requested lock
/// @param hooks display operations
void render_unlock_surface_if_flag(
    const KingdomsSoftwareBackend& backend, uint8_t request, const FrameHooks& hooks
);

namespace SoftwareMmxBackend {
/// Initializes the ordinary software renderer and selects the wide pixel operations.
///
/// @param[in,out] backend renderer to initialize
/// @param calls wide renderer's operation table
/// @param[in,out] hooks software initialization
/// @return the initialized renderer
KingdomsSoftwareMmxBackend&
construct(KingdomsSoftwareMmxBackend& backend, oa_ref32 calls, SoftwareHooks& hooks);

/// Fills complete four-pixel groups with a 5-5-5 colour.
///
/// @param backend frame dimensions and cached pixels
/// @param colour packed RGB with blue in the low byte
/// @param hooks pixel access
/// @quirk A final partial group keeps its previous pixels.
void clear(
    const KingdomsSoftwareMmxBackend& backend,
    uint32_t colour,
    int32_t,
    int32_t,
    const FrameHooks& hooks
);

/// Copies whole rows, eight bytes at a time for an aligned surface and width.
///
/// @param backend frame width and cached pixels
/// @param surface locked destination with height and signed byte pitch
/// @param hooks pixel access
void copy_rows(
    const KingdomsSoftwareMmxBackend& backend,
    const SurfaceDescription& surface,
    const FrameHooks& hooks
);

/// Expands complete groups of four pixels from 1-5-5-5 to 5-6-5.
///
/// @param backend frame width and cached pixels
/// @param surface locked destination with height and signed byte pitch
/// @param hooks pixel access
/// @quirk Each row keeps its last incomplete group. The low green bit is zero.
void convert_rows(
    const KingdomsSoftwareMmxBackend& backend,
    const SurfaceDescription& surface,
    const FrameHooks& hooks
);
} // namespace SoftwareMmxBackend

/// Sizes a texture and builds each smaller level from the full picture.
///
/// @param[in,out] texture destination, retaining the device format and sample size for unknown formats
/// @param device size query and nonzero byte alignment
/// @param format picture encoding
/// @param width top level columns
/// @param height top level rows
/// @param pixels top level block in images, with space for lower levels when borrowed
/// @param mips nonzero to generate lower levels except for format six
/// @param tag caller's texture tag
/// @param copy nonzero to allocate a separate block
/// @param[in,out] images storage of the picture and its levels
/// @param hooks device size query
/// @return the initialized texture
TextureMetrics& render_init_texture_metrics(
    TextureMetrics& texture,
    const TextureDevice& device,
    int32_t format,
    int32_t width,
    int32_t height,
    oa_ref32 pixels,
    int32_t mips,
    uint32_t tag,
    uint8_t copy,
    ImageBuffers& images,
    const TextureHooks& hooks
);

} // namespace oa::kingdoms::present::core
