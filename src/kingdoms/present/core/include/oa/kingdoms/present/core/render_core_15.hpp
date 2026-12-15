// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Software display modes, frame presentation and the renderer factory.
#pragma once
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/core/render_core_16.hpp"

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists missing software display operations.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_15() noexcept;

#pragma pack(push, 1)

struct DrawSettings {
    oa_ref32 instance{};
    oa_ref32 window{};
    int32_t width{};
    int32_t height{};
    int32_t depth{};
    oa_ref32 extra{};
};

OA_ASSERT_SIZE(DrawSettings, 0x18);
OA_ASSERT_OFFSET(DrawSettings, instance, 0x0);
OA_ASSERT_OFFSET(DrawSettings, window, 0x4);
OA_ASSERT_OFFSET(DrawSettings, width, 0x8);
OA_ASSERT_OFFSET(DrawSettings, height, 0xc);
OA_ASSERT_OFFSET(DrawSettings, depth, 0x10);
OA_ASSERT_OFFSET(DrawSettings, extra, 0x14);

struct DrawFlags {
    uint8_t fullscreen{};
    uint8_t extended{};
};

OA_ASSERT_SIZE(DrawFlags, 0x2);
OA_ASSERT_OFFSET(DrawFlags, fullscreen, 0x0);
OA_ASSERT_OFFSET(DrawFlags, extended, 0x1);

struct CursorShape {
    oa_ref32 texture{};
    int32_t width{};
    int32_t height{};
    int32_t hot_x{};
    int32_t hot_y{};
    uint32_t scale_x{};
    uint32_t scale_y{};
};

OA_ASSERT_SIZE(CursorShape, 0x1c);
OA_ASSERT_OFFSET(CursorShape, texture, 0x0);
OA_ASSERT_OFFSET(CursorShape, width, 0x4);
OA_ASSERT_OFFSET(CursorShape, height, 0x8);
OA_ASSERT_OFFSET(CursorShape, hot_x, 0xc);
OA_ASSERT_OFFSET(CursorShape, hot_y, 0x10);
OA_ASSERT_OFFSET(CursorShape, scale_x, 0x14);
OA_ASSERT_OFFSET(CursorShape, scale_y, 0x18);

struct SoftwareDisplay {
    oa_ref32 spans[6][8]{};
    oa_ref32 window_dc{};
    oa_ref32 memory_dc{};
    oa_ref32 driver{};
    oa_ref32 device{};
    oa_ref32 primary{};
    oa_ref32 back{};
    uint32_t convert{};
    oa_ref32 bitmap{};
    oa_ref32 frame{};
    oa_ref32 allocation{};
};

OA_ASSERT_SIZE(SoftwareDisplay, 0xe8);
OA_ASSERT_OFFSET(SoftwareDisplay, spans, 0x0);
OA_ASSERT_OFFSET(SoftwareDisplay, window_dc, 0xc0);
OA_ASSERT_OFFSET(SoftwareDisplay, memory_dc, 0xc4);
OA_ASSERT_OFFSET(SoftwareDisplay, driver, 0xc8);
OA_ASSERT_OFFSET(SoftwareDisplay, device, 0xcc);
OA_ASSERT_OFFSET(SoftwareDisplay, primary, 0xd0);
OA_ASSERT_OFFSET(SoftwareDisplay, back, 0xd4);
OA_ASSERT_OFFSET(SoftwareDisplay, convert, 0xd8);
OA_ASSERT_OFFSET(SoftwareDisplay, bitmap, 0xdc);
OA_ASSERT_OFFSET(SoftwareDisplay, frame, 0xe0);
OA_ASSERT_OFFSET(SoftwareDisplay, allocation, 0xe4);

struct SoftwareFrame {
    PictureRect clip{};
    uint32_t mode{};
    uint8_t stop{};
    uint8_t phase{};
    uint8_t reserved_after_phase[2]{};
    oa_ref32 cursor{};
    oa_ref32 saved[3]{};
    int32_t cursor_x{};
    int32_t cursor_y{};
    CursorShape next{};
    uint32_t counts[6][8]{};
};

OA_ASSERT_SIZE(SoftwareFrame, 0x10c);
OA_ASSERT_OFFSET(SoftwareFrame, clip, 0x0);
OA_ASSERT_OFFSET(SoftwareFrame, mode, 0x10);
OA_ASSERT_OFFSET(SoftwareFrame, stop, 0x14);
OA_ASSERT_OFFSET(SoftwareFrame, phase, 0x15);
OA_ASSERT_OFFSET(SoftwareFrame, reserved_after_phase, 0x16);
OA_ASSERT_OFFSET(SoftwareFrame, cursor, 0x18);
OA_ASSERT_OFFSET(SoftwareFrame, saved, 0x1c);
OA_ASSERT_OFFSET(SoftwareFrame, cursor_x, 0x28);
OA_ASSERT_OFFSET(SoftwareFrame, cursor_y, 0x2c);
OA_ASSERT_OFFSET(SoftwareFrame, next, 0x30);
OA_ASSERT_OFFSET(SoftwareFrame, counts, 0x4c);

#pragma pack(pop)

/// The two blocks on either side of the backend's blending and colour keys.
struct SoftwareFields {
    SoftwareDisplay display{};
    SoftwareFrame frame{};
};

/// Reads the complete display settings in the draw prefix.
/// @param backend current display
/// @return its window and pixel dimensions
[[nodiscard]] DrawSettings draw_settings(const KingdomsSoftwareBackend& backend) noexcept;
/// Reads the display selection byte.
/// @param backend current display
/// @return nonzero for full screen
[[nodiscard]] uint8_t fullscreen(const KingdomsSoftwareBackend& backend) noexcept;
/// Reads the software display's device, span and cursor state.
/// @param backend current display
/// @return software state after the common draw prefix
[[nodiscard]] SoftwareFields software_fields(const KingdomsSoftwareBackend& backend) noexcept;
/// Updates the display and frame blocks, preserving the draw prefix, blending and keys.
/// @param[in,out] backend current display
/// @param fields updated software state
void set_software_fields(KingdomsSoftwareBackend& backend, const SoftwareFields& fields) noexcept;
#pragma pack(push, 1)

/// A software texture holds either packed colour samples or indices into a palette.
struct SoftwareTexture {
    uint32_t width{};
    uint32_t height{};
    uint32_t format{};
    oa_ref32 samples{};
    oa_ref32 indices{};
    uint8_t owns_pixels{};
    oa_ref32 palette{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SoftwareTexture, 25);
OA_ASSERT_OFFSET(SoftwareTexture, width, 0);
OA_ASSERT_OFFSET(SoftwareTexture, height, 4);
OA_ASSERT_OFFSET(SoftwareTexture, format, 8);
OA_ASSERT_OFFSET(SoftwareTexture, samples, 12);
OA_ASSERT_OFFSET(SoftwareTexture, indices, 16);
OA_ASSERT_OFFSET(SoftwareTexture, owns_pixels, 20);
OA_ASSERT_OFFSET(SoftwareTexture, palette, 21);

/// Binds an existing plane or builds an owned copy for software drawing.
///
/// @param[out] texture the new texture
/// @param access the renderer's address and reference lookups, required for a copy
/// @param source the first byte of the tightly packed plane
/// @param format the input encoding of unpaletted pixels
/// @param width the number of pixels per row
/// @param height the number of rows
/// @param palette the colour table for byte indices, or zero for direct colour
/// @param copy_pixels nonzero to keep a private copy, converting direct colour to 1-5-5-5
/// @return the supplied texture
/// @quirk An unrecognised direct colour encoding still reserves the sample plane.
SoftwareTexture& render_build_texture(
    SoftwareTexture& texture,
    const PictureAccess& access,
    oa_ref32 source,
    uint32_t format,
    uint32_t width,
    uint32_t height,
    oa_ref32 palette,
    uint8_t copy_pixels
);

/// Releases owned indices before owned colour samples, leaving the record unchanged.
///
/// @param texture the texture being discarded
/// @param access the renderer's address lookup, required for each owned plane
void render_release_flagged_pair(const SoftwareTexture& texture, const PictureAccess& access);

/// Replaces a texture's colour table without changing its pixels.
///
/// @param[in,out] texture the texture to recolour
/// @param palette the replacement colour table
void render_set_texture_palette(SoftwareTexture& texture, oa_ref32 palette) noexcept;
#pragma pack(push, 1)

/// One display mode, with dimensions in pixels and depth in bits per pixel.
struct DisplayMode {
    uint32_t width{};
    uint32_t height{};
    uint32_t depth{};
};

/// A display mode filter or a locked surface with a byte pitch and pixel handle.
struct SurfaceDescription {
    uint32_t size{};
    uint32_t flags{};
    uint32_t height{};
    uint32_t width{};
    int32_t pitch{};
    uint32_t back_buffers{};
    uint8_t reserved_before_pixels[12]{}; ///< cleared for a mode request
    oa_ref32 pixels{};
    uint8_t colour_keys[32]{};
    uint32_t format_size{};
    uint32_t format_flags{};
    uint32_t four_cc{};
    uint32_t bit_count{};
    uint32_t channel_masks[4]{};
    uint32_t caps{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(DisplayMode, 12);
OA_ASSERT_OFFSET(DisplayMode, width, 0);
OA_ASSERT_OFFSET(DisplayMode, height, 4);
OA_ASSERT_OFFSET(DisplayMode, depth, 8);
OA_ASSERT_SIZE(SurfaceDescription, 108);
OA_ASSERT_OFFSET(SurfaceDescription, size, 0);
OA_ASSERT_OFFSET(SurfaceDescription, flags, 4);
OA_ASSERT_OFFSET(SurfaceDescription, height, 8);
OA_ASSERT_OFFSET(SurfaceDescription, width, 12);
OA_ASSERT_OFFSET(SurfaceDescription, pitch, 16);
OA_ASSERT_OFFSET(SurfaceDescription, back_buffers, 20);
OA_ASSERT_OFFSET(SurfaceDescription, reserved_before_pixels, 24);
OA_ASSERT_OFFSET(SurfaceDescription, pixels, 36);
OA_ASSERT_OFFSET(SurfaceDescription, colour_keys, 40);
OA_ASSERT_OFFSET(SurfaceDescription, format_size, 72);
OA_ASSERT_OFFSET(SurfaceDescription, format_flags, 76);
OA_ASSERT_OFFSET(SurfaceDescription, four_cc, 80);
OA_ASSERT_OFFSET(SurfaceDescription, bit_count, 84);
OA_ASSERT_OFFSET(SurfaceDescription, channel_masks, 88);
OA_ASSERT_OFFSET(SurfaceDescription, caps, 104);

/// Appends a window size if both buffers fit in the desktop's pixel budget.
/// @param[out] modes caller's mode storage
/// @param[in,out] count number of modes already written
/// @param width width in pixels
/// @param height height in pixels
/// @param budget signed byte budget
void render_append_sized_mode(
    std::span<DisplayMode> modes, uint32_t& count, uint32_t width, uint32_t height, int32_t budget
);

/// Accepts a device mode only when its buffers leave memory to spare.
/// @param surface mode offered by the display device
/// @param[out] modes caller's mode storage
/// @param[in,out] count number of modes already written
/// @param budget unsigned byte budget
/// @return one to continue enumeration
/// @quirk A device mode at the exact budget is excluded even though the same window size fits.
[[nodiscard]] int32_t render_enum_display_modes(
    const SurfaceDescription& surface,
    std::span<DisplayMode> modes,
    uint32_t& count,
    uint32_t budget
);

/// Display operations used by software rendering. A missing operation ends the program on use.
struct ModeHooks {
    void* context{};
    /// Reads a desktop dimension in pixels. Index one gives height, zero gives width.
    int32_t (*metric)(void*, int32_t index){};
    /// Fills total and free byte counts for the device and capability mask. Status is ignored.
    int32_t (*memory)(
        void*, oa_ref32 device, uint32_t caps, uint32_t& total, uint32_t& available
    ){};
    /// Calls accept for each matching mode with the caller's list, count and budget. Negative status means failure.
    int32_t (*enumerate)(
        void*,
        oa_ref32 device,
        uint32_t flags,
        const SurfaceDescription& filter,
        std::span<DisplayMode> modes,
        uint32_t& count,
        uint32_t budget,
        decltype(&render_enum_display_modes) accept
    ){};
};

/// Display and cursor operations. Every callback is required when reached.
/// The display owner serializes worker updates with reads of the backend.
struct SoftwareHooks {
    void* context{};
    PictureAccess access{};
    PaletteLock lock{};
    oa_ref32 draw_calls{};
    oa_ref32 software_calls{};
    oa_ref32 copy_indexed{}, blend_span{}, sample_span{}, indexed_span{}, scaled_span{},
        skip_span{};
    /// Starts cursor updates on this backend with the given stack size in bytes.
    void (*start_worker)(void*, KingdomsSoftwareBackend&, uint32_t){};
    /// Waits in milliseconds and lets the worker clear the stop request.
    void (*sleep)(void*, KingdomsSoftwareBackend&, uint32_t){};
    /// Reopens this display with instance, window, mode text, dimensions, depth and full-screen selection. Returns the full status.
    uint32_t (*rebuild)(
        void*,
        KingdomsSoftwareBackend&,
        oa_ref32,
        oa_ref32,
        oa_ref32,
        int32_t,
        int32_t,
        int32_t,
        uint32_t
    ){};
    /// Drops one display object reference.
    void (*release)(void*, oa_ref32){};
    /// Restores window cooperation on the device with the specified flags.
    void (*normal)(void*, oa_ref32, oa_ref32, uint32_t){};
    /// Deletes the bitmap backing the window.
    void (*delete_bitmap)(void*, oa_ref32){};
    /// Deletes the offscreen drawing context.
    void (*delete_dc)(void*, oa_ref32){};
    /// Releases the window's drawing context.
    void (*release_dc)(void*, oa_ref32, oa_ref32){};
    /// Stores the new cursor shape in the seven words of the draw prefix.
    void (*store_cursor)(void*, KingdomsDrawPrefix&, CursorShape){};
    /// Builds the cursor mask from the current texture in this backend.
    void (*prepare)(void*, KingdomsSoftwareBackend&){};
    /// Supplies the window origin in screen pixels.
    void (*origin)(void*, oa_ref32, int32_t&, int32_t&){};
    /// Supplies the pointer position in screen pixels.
    void (*position)(void*, int32_t&, int32_t&){};
    /// Saves the clipped frame below the cursor into the first buffer at the supplied frame pitch in pixels.
    void (*save)(void*, KingdomsSoftwareBackend&, oa_ref32, oa_ref32, int32_t){};
    /// Draws the masked cursor into a frame with pixel coordinates, dimensions and pitch.
    void (*paint)(
        void*,
        KingdomsSoftwareBackend&,
        uint8_t,
        oa_ref32,
        int32_t,
        int32_t,
        int32_t,
        int32_t,
        int32_t
    ){};
    /// Gets a drawing context for the window.
    oa_ref32 (*get_dc)(void*, oa_ref32){};
    /// Copies a rectangle between context origins with the given raster operation. Returns zero on failure.
    uint32_t (*blit)(void*, oa_ref32, int32_t, int32_t, oa_ref32, uint32_t){};
    /// Formats the last display error into the supplied buffer.
    void (*format_error)(void*, uint32_t, std::span<char>){};
    /// Queries the primary surface and returns the full loss status.
    uint32_t (*lost)(void*, oa_ref32){};
    /// Restores the primary surface and returns the full status.
    uint32_t (*restore)(void*, oa_ref32){};
    /// Locks the whole surface, filling its descriptor and returning negative on failure.
    int32_t (*lock_surface)(void*, oa_ref32, SurfaceDescription&, uint32_t){};
    /// Unlocks the whole surface.
    void (*unlock)(void*, oa_ref32){};
    /// Presents the next page on the primary surface with the given flags.
    void (*flip)(void*, oa_ref32, uint32_t){};
};

/// Constructs and opens displays. Every operation is required on its path.
/// Constructors initialize the supplied allocation, and initializers return the full status.
struct FactoryHooks {
    void* context{};
    PictureAccess access{};
    SoftwareHooks software{};
    /// Constructs the wide integer renderer in place.
    void (*wide)(void*, KingdomsSoftwareBackend&){};
    /// Constructs a card renderer in place.
    void (*card)(void*, KingdomsCardBackend&){};
    /// Constructs a full-screen renderer in place.
    void (*screen)(void*, KingdomsFullScreenBackend&){};
    /// Opens the selected display with its instance, window, mode text, size, depth, extra option and full-screen bit.
    uint32_t (*init)(
        void*,
        KingdomsDrawPrefix&,
        oa_ref32,
        oa_ref32,
        oa_ref32,
        int32_t,
        int32_t,
        int32_t,
        oa_ref32,
        uint32_t
    ){};
    /// Opens a sized display without the extra option.
    uint32_t (*init_sized)(
        void*,
        KingdomsDrawPrefix&,
        oa_ref32,
        oa_ref32,
        oa_ref32,
        int32_t,
        int32_t,
        int32_t,
        uint32_t
    ){};
    /// Destroys a failed display, freeing it when bit zero is set.
    void (*destroy)(void*, KingdomsDrawPrefix&, uint32_t){};
};

struct RendererFactory {
    /// Rewinds the mode search to before the first entry.
    /// @param[in,out] factory display mode tables
    static void reset_mode_index(KingdomsRendererFactory& factory) noexcept;
    /// Selects required display capabilities and restarts enumeration.
    /// @param[in,out] factory display mode tables
    /// @param mask required capability bits
    static void set_mask(KingdomsRendererFactory& factory, uint32_t mask) noexcept;

    /// Opens a display with an additional mode option.
    /// @param factory selected mode and tables
    /// @param[in,out] hooks display constructors and operations
    /// @param instance application instance
    /// @param window display window
    /// @param width frame width in pixels
    /// @param height frame height in pixels
    /// @param depth bits per pixel
    /// @param extra additional option, or existing display for an external mode
    /// @return the newly opened display, or null on failure
    [[nodiscard]] static KingdomsDrawPrefix* create_backend(
        const KingdomsRendererFactory& factory,
        FactoryHooks& hooks,
        oa_ref32 instance,
        oa_ref32 window,
        int32_t width,
        int32_t height,
        int32_t depth,
        oa_ref32 extra
    );
    /// Opens a display of the requested size.
    /// @param factory selected mode and tables
    /// @param[in,out] hooks display constructors and operations
    /// @param instance application instance
    /// @param window display window
    /// @param width frame width in pixels
    /// @param height frame height in pixels
    /// @param depth bits per pixel, or existing display for an external mode
    /// @return the newly opened display, or null on failure
    [[nodiscard]] static KingdomsDrawPrefix* create_sized(
        const KingdomsRendererFactory& factory,
        FactoryHooks& hooks,
        oa_ref32 instance,
        oa_ref32 window,
        int32_t width,
        int32_t height,
        int32_t depth
    );
};

/// Releases the surfaces, window resources and cursor storage in display order.
/// @param[in,out] backend display to close
/// @param[in,out] hooks device and window operations
/// @quirk Window handles remain stored until the next reset.
void render_log_blend_mode(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
} // namespace oa::kingdoms::present::core
