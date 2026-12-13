// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture files and the interface's image cache.
#pragma once

#include "oa/formats/jpeg.hpp"
#include "oa/formats/png.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/surface.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::present::core {

/// Returns the remaining names without bodies.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_19() noexcept;

/// Packs a picture colour into the frame's 1-5-5-5 format.
///
/// @param red red, 0 to 255
/// @param green green, 0 to 255
/// @param blue blue, 0 to 255
/// @param opaque set bit 15 for JPEG and opaque GIF samples, clear it for PNG
/// @return the stored sample
[[nodiscard]] uint16_t
picture_sample(uint8_t red, uint8_t green, uint8_t blue, bool opaque) noexcept;

/// Stores decoded RGB rows in a frame of the same dimensions.
///
/// @param rgb first row of RGB triples
/// @param width pixels in each row
/// @param height number of rows
/// @param row_bytes distance between rows in bytes
/// @param[out] picture output frame, whose dimensions must match or the program ends
/// @param opaque whether to set bit 15
void store_picture(
    const uint8_t* rgb,
    int32_t width,
    int32_t height,
    int32_t row_bytes,
    surface::Frame& picture,
    bool opaque = true
) noexcept;

/// Owns the blocks named by a group of picture files. Zero denotes no block.
/// A text reference names the characters, with the share byte held alongside.
class ImageBuffers {
  public:

    /// Allocates a block and gives it a 32-bit reference.
    /// @param size requested bytes
    /// @return the block reference
    [[nodiscard]] oa_ref32 allocate(std::size_t size);
    /// Releases a block.
    /// @param block reference to free, or zero
    void release(oa_ref32 block);
    /// Resolves a live reference.
    /// @param block reference returned by allocate or the characters of a name
    /// @return the entire block, including the share byte for a name
    [[nodiscard]] std::span<uint8_t> bytes(oa_ref32 block) const;
    /// Makes a counted path for a picture load.
    /// @param path file name
    /// @return the string consumed by the loader
    [[nodiscard]] KingdomsStringObject name(std::string_view path);

  private:

    struct Block {
        std::unique_ptr<uint8_t[]> data{};
        std::size_t size{};
    };

    std::vector<Block> blocks_{};
};

/// A JPEG file and its packed pixels.
struct JPGFile {
    KingdomsPictureFile file{};
    oa_ref32 samples{};
    int32_t columns{};
    int32_t rows{};

    /// Clears the picture, drops its name and restores the base file's calls.
    /// @param[in,out] buffers storage for the picture and name
    /// @param jpg_calls reference to the JPEG operations
    /// @param file_calls reference to the base operations
    void destroy(ImageBuffers& buffers, oa_ref32 jpg_calls, oa_ref32 file_calls);

    /// Clears the previous picture and loads a JPEG with bit 15 set.
    /// @param[in,out] buffers storage for the picture and path
    /// @param assets mounted game files
    /// @param path counted file name consumed on every path
    /// @param diagnostic optional sink for JPEG messages before the load returns
    /// @return one on success, zero on failure
    [[nodiscard]] int32_t load(
        ImageBuffers& buffers,
        const AssetStore& assets,
        KingdomsStringObject path,
        formats::jpeg::DiagnosticHooks diagnostic = {}
    );

    /// Returns the picture's pixels.
    /// @return packed sample reference or zero
    [[nodiscard]] oa_ref32 pixels() const noexcept;
    /// Returns the picture width.
    /// @return pixels in a row
    [[nodiscard]] int32_t width() const noexcept;
    /// Returns the picture height.
    /// @return number of rows
    [[nodiscard]] int32_t height() const noexcept;
    /// Releases the pixels and empties the name.
    /// @param[in,out] buffers storage for the picture and name
    /// @return this file
    JPGFile* clear(ImageBuffers& buffers);
};

/// Palette colour retained by an indexed PNG.
struct ImageColour {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t reserved{};
};

/// A PNG file with index bytes in owned_first and packed samples in owned_second.
struct pngfile {
    KingdomsPngFile image{};
    ImageColour palette[256]{};
    uint32_t width{};
    uint32_t height{};

    /// Replaces the picture and keeps its name even when the file cannot be read.
    /// @param[in,out] buffers storage for both planes and the path
    /// @param assets mounted game files
    /// @param path counted file name consumed on every path
    /// @param messages destinations for the PNG reader's messages
    /// @return one for an eight-bit indexed or RGB picture read to the end, zero otherwise
    /// @quirk A palette of fewer than 256 entries leaves the previous colours in place.
    [[nodiscard]] uint8_t read_image(
        ImageBuffers& buffers,
        const AssetStore& assets,
        KingdomsStringObject path,
        formats::png::Messages messages = {}
    );

    /// Expands the indices once and returns the cached samples.
    /// @param[in,out] buffers storage for indices and samples
    /// @return packed sample reference, or zero for no picture
    /// @quirk Each pixel uses two of the four bytes allocated for it. Bit 15 stays clear.
    [[nodiscard]] oa_ref32 pack_rgb565(ImageBuffers& buffers);
};

OA_ASSERT_SIZE(JPGFile, 0x20);
OA_ASSERT_OFFSET(JPGFile, file, 0);
OA_ASSERT_OFFSET(JPGFile, samples, 0x14);
OA_ASSERT_OFFSET(JPGFile, columns, 0x18);
OA_ASSERT_OFFSET(JPGFile, rows, 0x1c);
OA_ASSERT_SIZE(ImageColour, 4);
OA_ASSERT_OFFSET(ImageColour, red, 0);
OA_ASSERT_OFFSET(ImageColour, green, 1);
OA_ASSERT_OFFSET(ImageColour, blue, 2);
OA_ASSERT_OFFSET(ImageColour, reserved, 3);
OA_ASSERT_SIZE(pngfile, 0x424);
OA_ASSERT_OFFSET(pngfile, image, 0);
OA_ASSERT_OFFSET(pngfile, palette, 0x1c);
OA_ASSERT_OFFSET(pngfile, width, 0x41c);
OA_ASSERT_OFFSET(pngfile, height, 0x420);

/// Writes a picture as a baseline JPEG, expanding palette indices before compression.
///
/// @param path the file to create or replace
/// @param pixels packed RGB triples, or one byte per pixel with a palette, in row order
/// @param width picture width in pixels
/// @param height picture height in pixels
/// @param quality compression quality, clamped to the range 1 to 100
/// @param palette empty for RGB input, otherwise 256 RGB triples
/// @return 1 on success or 0 if the file cannot be opened or the picture cannot be written
[[nodiscard]] int32_t render_jpeg_open_file(
    const char* path,
    std::span<const uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    int32_t quality,
    std::span<const uint8_t> palette = {}
);

/// The interface's surface and image handlers. Each operation receives its
/// object's reference after the context and returns a full 32-bit value.
struct ImageSlotHooks {
    void* context{};
    /// Creates a surface from a frame and the supplied or default palette.
    /// Returns its index, or -1 if no surface was available.
    int32_t (*store_frame)(void*, oa_ref32 surfaces, oa_ref32 frame, oa_ref32 palette){};
    /// Creates a surface from the 16-bit samples, using the low words of the
    /// dimensions. Returns its index, or -1 for missing pixels or no room.
    int32_t (*store_pixels)(
        void*, oa_ref32 surfaces, uint32_t width, uint32_t height, oa_ref32 pixels
    ){};
    /// Initializes an unnamed image slot with the surface and flags. Returns
    /// its index, or -1 for a negative surface or no free slot.
    int32_t (*claim)(void*, oa_ref32 images, int32_t surface, uint32_t flags){};
    /// Reads the slot's last word without changing it. Returns zero for an
    /// empty or out-of-range slot.
    uint32_t (*read)(void*, oa_ref32 images, int32_t index){};
};

/// Stores a frame as a surface and claims an image slot for it.
///
/// @param ui interface that owns the handlers
/// @param frame frame reference, or zero for no frame
/// @param flags image flags before marking the slot as a surface
/// @param palette palette reference, or zero for the default
/// @param hooks surface and image operations
/// @return the slot index, or -1 for a missing frame or failed allocation
[[nodiscard]] int32_t render_claim_image_slot(
    const KingdomsUi& ui,
    oa_ref32 frame,
    uint32_t flags,
    oa_ref32 palette,
    const ImageSlotHooks& hooks
);

/// Stores 16-bit samples as a surface and claims an image slot for it.
///
/// @param ui interface that owns the handlers
/// @param width image width in pixels
/// @param height image height in pixels
/// @param pixels reference to the samples
/// @param flags image flags before marking the slot as a surface
/// @param hooks surface and image operations
/// @return the slot index, or -1 if either handler fails
[[nodiscard]] int32_t render_claim_image_slot_from_lookup(
    const KingdomsUi& ui,
    uint32_t width,
    uint32_t height,
    oa_ref32 pixels,
    uint32_t flags,
    const ImageSlotHooks& hooks
);

/// Reads the image slot's last word through the interface's image handler.
///
/// @param ui interface that owns the handler
/// @param index image slot, including the empty slot -1
/// @param hooks image operations
/// @return the stored value or zero for a missing image
[[nodiscard]] uint32_t
render_read_image_slot_field(const KingdomsUi& ui, int32_t index, const ImageSlotHooks& hooks);
} // namespace oa::kingdoms::present::core
