// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image slots.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <iosfwd>

namespace oa::kingdoms::present::core {

class ImageBuffers;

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

    /// Drops one reference and clears a slot with no remaining owners.
    /// @param index image index
    /// @quirk A transient image is cleared when just the cache reference remains.
    void release(int32_t index);

    /// Adds a reference to a live image.
    /// @param index image index
    void add_ref(int32_t index);

    /// Looks up a sequence by its prefixed file name without claiming a slot.
    /// @param path file name relative to the prefix
    /// @param part sequence name
    /// @param tag sequence selection
    /// @return the loader's result or zero without a loader
    [[nodiscard]] uint32_t load_joined(const char* path, const char* part, int32_t tag) const;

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

} // namespace oa::kingdoms::present::core
