// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image slots and the fire surface.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

class ImageBuffers;

/// Returns the names without bodies.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_08() noexcept;

/// Surface operations for an image cache. The loader reference selects the
/// receiver. Text is borrowed only until the operation returns.
struct ImageLoaderHooks {
    void* context{};
    /// Opens a surface and returns its signed handle, including -1 on failure. Required.
    int32_t (*open)(void*, oa_ref32 loader, const char* path, const char* part, int32_t tag){};
    /// Returns the full frame value for the selected sequence and tag. Required.
    uint32_t (*frame)(
        void*, oa_ref32 loader, const char* path, const char* part, int32_t sequence, int32_t tag
    ){};
    /// Drops the handle if live. Accepts -1 and returns nothing. Required.
    void (*release)(void*, oa_ref32 loader, int32_t handle){};
    /// Returns the full result of looking up the named sequence. Required.
    uint32_t (*joined)(void*, oa_ref32 loader, const char* path, const char* part, int32_t tag){};
    /// Writes both dimensions for a live handle, otherwise leaves them alone. Required.
    void (*extent)(void*, oa_ref32 loader, int32_t handle, int32_t* width, int32_t* height){};
    /// Draws the surface in the destination rectangle. No result. Required.
    void (*draw)(
        void*,
        oa_ref32 loader,
        int32_t handle,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        int32_t flags
    ){};
};

/// Binds the interface's image table to its storage and surface loader.
struct ImageHandler {
    KingdomsImageHandler& record;
    ImageBuffers& buffers;
    ImageLoaderHooks loader{};

    /// Creates the prefix and all empty image names.
    /// @param calls image operations
    /// @return the initialized table
    KingdomsImageHandler* construct(oa_ref32 calls);

    /// Releases single-owner images, then all names and surface handles.
    /// @param calls image operations
    /// @param base_calls operations left on the empty handler
    /// @quirk A handle cleared in the first pass is passed again as -1.
    void destroy(oa_ref32 calls, oa_ref32 base_calls);

    /// Reuses a matching pair of names, tag and flags or claims the first free slot.
    /// @param path file name relative to the prefix
    /// @param part sequence name, possibly empty
    /// @param tag frame selection
    /// @param flags drawing and lifetime flags
    /// @return image index or -1 for a null name or full table
    /// @quirk A new slot starts with two references even if opening the surface failed.
    [[nodiscard]] int32_t load(const char* path, const char* part, int32_t tag, int32_t flags);

    /// Loads an image with an empty sequence and tag zero.
    /// @param path file name relative to the prefix
    /// @param flags drawing and lifetime flags
    /// @return image index or -1 on failure
    [[nodiscard]] int32_t load_file(const char* path, int32_t flags);

    /// Drops one reference and clears a slot with no remaining owners.
    /// @param index image index
    /// @quirk A transient image is cleared when just the cache reference remains.
    void release(int32_t index);

    /// Adds a reference to a live image.
    /// @param index image index
    void add_ref(int32_t index);

    /// Reads two counted names and loads the saved image.
    /// @param[in,out] input stream positioned at the leading number
    /// @return image index or -1 for an empty, invalid or unavailable entry
    /// @quirk An empty sequence resets the tag to zero.
    [[nodiscard]] int32_t read_entry(std::istream& input);

    /// Writes a saved image entry and flushes the line.
    /// @param[out] output saved image stream
    /// @param index image index, with four zero fields written for an absent image
    void write_entry(std::ostream& output, int32_t index) const;

    /// Looks up a sequence by its prefixed file name without claiming a slot.
    /// @param path file name relative to the prefix
    /// @param part sequence name
    /// @param tag sequence selection
    /// @return the loader's result or zero without a loader
    [[nodiscard]] uint32_t load_joined(const char* path, const char* part, int32_t tag) const;

    /// Queries a live image's dimensions, leaving both unchanged if unavailable.
    /// @param index image index
    /// @param[in,out] width width in pixels
    /// @param[in,out] height height in pixels
    void image_extent(int32_t index, int32_t* width, int32_t* height) const;

    /// Draws a live image with its saved flags.
    /// @param x left edge in pixels
    /// @param y top edge in pixels
    /// @param width destination width in pixels
    /// @param height destination height in pixels
    /// @param index image index
    void draw_image(int32_t x, int32_t y, int32_t width, int32_t height, int32_t index) const;
};

/// Replaces the sequence name with an empty string and releases the surface.
/// @param[in,out] images image cache and storage
/// @param index valid image slot
void render_clear_image_slot(ImageHandler& images, int32_t index);

/// Reads the frame result held by a live image.
/// @param images image cache
/// @param index image index
/// @return the frame value, or zero for an absent image
[[nodiscard]] uint32_t
render_image_slot_dword(const KingdomsImageHandler& images, int32_t index) noexcept;

/// Releases each image whose sole remaining owner is the cache.
/// @param[in,out] images image cache and storage
void render_visit_live_image_slots(ImageHandler& images);

#pragma pack(push, 1)

/// One link of a fire surface's circular list. The head has no piece.
struct FireLink {
    oa_ref32 next{};
    oa_ref32 previous{};
    oa_ref32 piece{};
};

/// Part of an image drawn from a single surface.
struct FirePiece {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    float u{};
    float v{};
    oa_ref32 surface{};
    uint8_t owned{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(FireLink, 12);
OA_ASSERT_OFFSET(FireLink, next, 0);
OA_ASSERT_OFFSET(FireLink, previous, 4);
OA_ASSERT_OFFSET(FireLink, piece, 8);
OA_ASSERT_SIZE(FirePiece, 29);
OA_ASSERT_OFFSET(FirePiece, left, 0);
OA_ASSERT_OFFSET(FirePiece, top, 4);
OA_ASSERT_OFFSET(FirePiece, right, 8);
OA_ASSERT_OFFSET(FirePiece, bottom, 12);
OA_ASSERT_OFFSET(FirePiece, u, 16);
OA_ASSERT_OFFSET(FirePiece, v, 20);
OA_ASSERT_OFFSET(FirePiece, surface, 24);
OA_ASSERT_OFFSET(FirePiece, owned, 28);

/// Renderer access during surface teardown. All operations are required when reached.
struct FireDeviceHooks {
    void* context{};
    /// Returns the shared device holder, creating it on first use.
    oa_ref32 (*holder)(void*){};
    /// Enters the holder, increments lock depth and returns the device reference.
    oa_ref32 (*lock)(void*, oa_ref32 holder){};
    /// Ends the current frame on the device, with no result.
    void (*unlock_frame)(void*, oa_ref32 device){};
    /// Releases the piece's device surface and clears its surface reference in place.
    void (*release_surface)(void*, oa_ref32 device, FirePiece& piece){};
    /// Decrements lock depth and leaves the holder, with no result.
    void (*leave)(void*, oa_ref32 holder){};
};

struct SurfaceHandler {
    /// Creates a circular list for every fire image and initializes the palette tags.
    /// @param[out] fire table to initialize, preserving node padding
    /// @param[in,out] buffers storage for links
    /// @param base_calls base surface operations
    /// @param calls fire surface operations
    /// @return the initialized table
    static KingdomsFireSurface*
    init(KingdomsFireSurface& fire, ImageBuffers& buffers, oa_ref32 base_calls, oa_ref32 calls);
};

struct FireSurfHandler {
    /// Releases owned surfaces under the device lock and then frees the list heads.
    /// @param[in,out] fire table being destroyed
    /// @param[in,out] buffers storage for pieces and links
    /// @param device renderer operations
    /// @param calls fire surface operations
    /// @param base_calls base surface operations left on the table
    static void destroy(
        KingdomsFireSurface& fire,
        ImageBuffers& buffers,
        const FireDeviceHooks& device,
        oa_ref32 calls,
        oa_ref32 base_calls
    );
};

} // namespace oa::kingdoms::present::core
