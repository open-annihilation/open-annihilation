// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Blending and colour keys for software picture draws.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_07.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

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

struct FrameHooks;
struct PaletteLock;
struct DisplayMode;
struct ModeHooks;
struct SoftwareHooks;
struct SurfaceDescription;

struct ImageColour;
struct SoftwareSpan;
struct TextureCounts;

/// Operations supplied by the texture store and display owner. Each is required on use.
struct SoftwareBackendHooks {
    void* context{};
    /// The texture store names each pixel plane and resolves it during a draw.
    PictureAccess pixels{};
    decltype(&render_build_texture) build{render_build_texture};
    decltype(&render_release_flagged_pair) release_pixels{render_release_flagged_pair};
    /// Sets the device, window, extent, depth, options and both mode flags on the draw prefix.
    void (*configure)(
        void*,
        KingdomsDrawPrefix&,
        oa_ref32 device,
        oa_ref32 window,
        int32_t width,
        int32_t height,
        int32_t depth,
        int32_t flags,
        int32_t fullscreen,
        bool software
    ){};
    /// Opens the configured frame on the same backend and returns the full display result.
    uint32_t (*open_frame)(void*, KingdomsSoftwareBackend&){};
};

/// Three blends, two key settings, four picture kinds and two scale settings.
inline constexpr size_t software_draw_slots = 48;

/// The frame owner can replace individual writers when changing drawing modes.
struct SoftwareSpanHooks {
    void* context{};
    /// Writes the span into its frame. A missing writer ends drawing with an error.
    using Writer = void (*)(void*, const PictureAccess&, const SoftwareSpan&);
    std::array<Writer, software_draw_slots> writers{};
};

/// Builds the ordinary software drawing table.
/// @return writers in blend, key, picture and scaling order
[[nodiscard]] SoftwareSpanHooks software_span_writers();

/// Lists the software picture state routines still awaiting implementation.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_16() noexcept;

/// Changes the drawing state shared by indexed and truecolour pictures.
/// The frame clip must fit the frame. Pixel planes resolve through the texture store.
struct SoftwareBackend {
    KingdomsSoftwareBackend& record;
    surface::Frame& frame;
    ImageBuffers& buffers;
    TextureCounts& counts;
    SoftwareBackendHooks hooks{};
    SoftwareSpanHooks spans{software_span_writers()};
    std::array<uint32_t, software_draw_slots> draws{};
    bool fast_fill{};

    /// Configures a software display and creates its frame.
    /// @param device display device
    /// @param window receiving window
    /// @param width columns in pixels
    /// @param height rows in pixels
    /// @param depth bits per pixel
    /// @param flags display options
    /// @param fullscreen nonzero for full screen
    /// @return the display's frame creation result
    [[nodiscard]] uint32_t setup_frame(
        oa_ref32 device,
        oa_ref32 window,
        int32_t,
        int32_t width,
        int32_t height,
        int32_t depth,
        int32_t flags,
        int32_t fullscreen
    );

    /// Clips the sprite and texture coordinates together and counts the selected draw.
    /// @param texture picture record with dimensions in pixels
    /// @param quad clockwise corners with normalised texture coordinates
    void blit_sprite(const SoftwareTexture& texture, const HandlerQuad& quad);

    /// Fills a clipped rectangle with black or darkens its existing samples.
    /// @param quad clockwise corners in pixels, starting at the top left
    /// @quirk Fast shading uses the complementary weight and shares it across even-width pairs.
    void fill_span(const HandlerQuad& quad);

    /// Creates a texture with a private pixel copy and updates storage peaks.
    /// @param format source pixel format
    /// @param width columns in pixels
    /// @param height rows in pixels
    /// @param pixels source block
    /// @param palette borrowed ramp or zero for direct colour
    /// @return the allocated texture reference
    [[nodiscard]] oa_ref32 track_create(
        int32_t format, int32_t width, int32_t height, oa_ref32 pixels, int32_t, oa_ref32 palette
    );

    /// Registers borrowed pixels and updates storage peaks.
    /// @param format source pixel format
    /// @param width columns in pixels
    /// @param height rows in pixels
    /// @param pixels borrowed block
    /// @param palette borrowed ramp or zero for direct colour
    /// @return the allocated texture reference
    [[nodiscard]] oa_ref32
    bind_surface(int32_t format, int32_t width, int32_t height, oa_ref32 pixels, oa_ref32 palette);

    /// Counts a texture change and its pixel bytes without updating peaks.
    /// @param texture changed picture
    void track_bytes(const SoftwareTexture& texture);

    /// Replaces the borrowed palette without changing pixel ownership.
    /// @param[in,out] texture picture receiving the ramp
    /// @param palette new ramp reference
    void set_surface_palette(SoftwareTexture& texture, oa_ref32 palette);

    /// Subtracts live storage, releases owned pixels and frees the texture.
    /// @param[in,out] handle texture reference cleared after release, or zero
    void release_surface(oa_ref32& handle);

    /// Packs 256 RGB entries into a newly allocated 5-5-5 ramp.
    /// @param entries red, green, blue and one ignored byte per entry
    /// @return the ramp reference or zero on allocation failure
    [[nodiscard]] oa_ref32 pack_palette(std::span<const ImageColour, 256> entries);

    /// Releases an image block and clears the reference.
    /// @param[in,out] handle image block reference or zero
    void free_block(oa_ref32& handle);

    /// Draws both endpoints of a clipped line.
    /// @param x first column in pixels
    /// @param y first row in pixels
    /// @param u last column in pixels
    /// @param v last row in pixels
    /// @param colour packed 1-5-5-5 sample
    void draw_line(int32_t x, int32_t y, int32_t u, int32_t v, uint16_t colour);

    /// Plots points with the high opacity bit set.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    void plot_points(std::span<const HandlerVertex> vertices, int32_t count);

    /// Plots points with the high opacity bit set.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param indices vertex numbers in drawing order
    /// @param count signed number of indices
    void plot_indexed_points(
        std::span<const HandlerVertex> vertices,
        int32_t,
        std::span<const uint16_t> indices,
        int32_t count
    );

    /// Draws separate pairs in the colour of each second vertex.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    /// @quirk An odd count for separate lines still consumes the final partner.
    void draw_lines(std::span<const HandlerVertex> vertices, int32_t count);

    /// Draws separate pairs in the colour of each second vertex.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param indices vertex numbers in drawing order
    /// @param count signed number of indices
    /// @quirk An odd count for separate lines still consumes the final partner.
    void draw_indexed_lines(
        std::span<const HandlerVertex> vertices,
        int32_t,
        std::span<const uint16_t> indices,
        int32_t count
    );

    /// Joins consecutive vertices in the colour of each arrival.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    /// @quirk The first vertex is required even for a count of zero.
    void draw_line_strip(std::span<const HandlerVertex> vertices, int32_t count);

    /// Joins consecutive vertices in the colour of each arrival.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param indices vertex numbers in drawing order
    /// @param count signed number of indices
    /// @quirk The first vertex is required even for a count of zero.
    void draw_indexed_strip(
        std::span<const HandlerVertex> vertices,
        int32_t,
        std::span<const uint16_t> indices,
        int32_t count
    );

    /// Draws points, independent pairs or a strip.
    /// @param mode one for points, two for pairs, three for a strip, otherwise ignored
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    /// @quirk An odd count for separate lines still consumes the final partner.
    void draw_batch(int32_t mode, std::span<const HandlerVertex> vertices, int32_t count);

    /// Draws points, independent pairs or a strip.
    /// @param mode one for points, two for pairs, three for a strip, otherwise ignored
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param vertex_count size of the supplied vertex list
    /// @param indices vertex numbers in drawing order
    /// @param count signed number of indices
    /// @quirk An odd count for separate lines still consumes the final partner.
    void draw_indexed_batch(
        int32_t mode,
        std::span<const HandlerVertex> vertices,
        int32_t vertex_count,
        std::span<const uint16_t> indices,
        int32_t count
    );

    /// Selects blending or toggles colour keying independently of blending.
    /// Other codes leave the drawing state unchanged.
    /// @param state 4 for copy, 5 for average, 6 for weighted blend, 7 to ignore keys or 8 to use them
    void set_state(int32_t state) noexcept;

    /// Sets the transparent sample without changing whether keying is enabled.
    /// @param rgb packed RGB colour with red in bits 16 to 23, green in 8 to 15 and blue in 0 to 7
    void set_color16(uint32_t rgb) noexcept;

    /// Sets the transparent palette index without changing whether keying is enabled.
    /// @param index palette index in the low byte
    void set_color8(uint32_t index) noexcept;

    /// Sets up software drawing and starts cursor updates before installing the span table.
    /// @param[in,out] backend display to initialize
    /// @param[in,out] hooks draw operations and worker start
    /// @return the initialized backend
    static KingdomsSoftwareBackend&
    construct(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
    /// Clears device and cursor references while retaining clipping and the cursor position.
    /// @param[in,out] backend current display
    static void reset_fields(KingdomsSoftwareBackend& backend) noexcept;
    /// Requests a worker stop and releases the display after at most twenty waits.
    /// @param[in,out] backend display to close
    /// @param[in,out] hooks worker and device operations
    static void destroy(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
    /// Toggles window and full-screen drawing when the requested mode differs.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    /// @param flag zero to toggle, one for full screen, two for windowed
    /// @return one if unchanged, zero for an invalid request, otherwise the full reopen result
    [[nodiscard]] static uint32_t
    set_mode_flag(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, uint32_t flag);
    /// Changes the pixel dimensions while keeping the depth.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    /// @param width new width in pixels
    /// @param height new height in pixels
    /// @return the size change result
    [[nodiscard]] static uint32_t
    resize(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, int32_t width, int32_t height);
    /// Reopens a display only when dimensions or depth change.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    /// @param width new width in pixels
    /// @param height new height in pixels
    /// @param depth new bits per pixel
    /// @return one if unchanged, otherwise the full reopen result
    [[nodiscard]] static uint32_t set_size(
        KingdomsSoftwareBackend& backend,
        SoftwareHooks& hooks,
        int32_t width,
        int32_t height,
        int32_t depth
    );
    /// Composes the cursor and presents the frame to the window or a locked surface.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    static void present(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
    /// Reports the software renderer's texture capabilities.
    /// @param selector texture constraint or feature to query
    /// @return zero for absent features, one for enabled features and minimum sizes, or the maximum dimension or aspect ratio
    [[nodiscard]] static int32_t query_value(int32_t selector) noexcept;

    /// Lists 16-bit display modes in desktop size order or device enumeration order.
    /// @param backend current renderer and active frame dimensions
    /// @param[out] modes storage for the eight window sizes or the device's mode list
    /// @param hooks desktop and device operations
    /// @return number of accepted modes, or zero when enumeration fails
    [[nodiscard]] static uint32_t enum_modes(
        const KingdomsSoftwareBackend& backend, std::span<DisplayMode> modes, const ModeHooks& hooks
    );
    /// Saves the frame as a bottom-up bitmap.
    ///
    /// @param backend the draw settings for this frame
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param path the file to create or replace
    /// @return one if the file opened, zero otherwise
    /// @quirk Scan lines contain exactly three bytes per pixel with no padding.
    [[nodiscard]] static uint32_t write_bmp(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        const std::filesystem::path& path
    );

    /// Reads a rectangle into consecutive packed rows without clipping.
    ///
    /// @param backend the draw settings supplying the source pitch
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param x the starting column in pixels
    /// @param y the starting row in pixels
    /// @param width the number of pixels per row
    /// @param rows the number of rows to read
    /// @param[out] destination the space for the requested rectangle
    static void read_rect(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        int32_t x,
        int32_t y,
        uint32_t width,
        int32_t rows,
        std::span<uint8_t> destination
    ) noexcept;

    /// Copies packed frame rows to the locked display, leaving pitch padding untouched.
    ///
    /// @param backend the draw settings supplying the row width
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param surface the locked display's row count, byte pitch and pixel reference
    /// @param[out] destination the resolved first row with room for all rows at the given pitch
    static void copy_rows(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        const SurfaceDescription& surface,
        std::span<uint8_t> destination
    ) noexcept;

    /// Expands 1-5-5-5 samples into a locked 5-6-5 display in groups of two or four.
    ///
    /// @param backend the draw settings supplying the row width
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param surface the locked display's row count and byte pitch
    /// @param[out] destination the resolved first row with room for all rows at the given pitch
    /// @param paired whether to read two pixel pairs before each store
    /// @quirk The low green bit stays clear and only complete groups are written.
    static void convert_rows(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        const SurfaceDescription& surface,
        std::span<uint8_t> destination,
        bool paired = true
    ) noexcept;

    /// Returns the cached frame and computes its row stride.
    ///
    /// @param backend frame dimensions, depth and pixel reference
    /// @param[out] pitch bytes per row, dropping partial bytes per pixel
    /// @return cached pixel reference
    [[nodiscard]] static oa_ref32 lock_bits(const KingdomsSoftwareBackend& backend, int32_t& pitch);

    /// Marks the frame and draws a cursor over its saved background.
    ///
    /// @param[in,out] backend display and cursor state
    /// @param[in,out] lock cursor lock shared with the pointer update
    /// @param hooks display and pixel access
    /// @quirk A failed display lock still sets the frame mark.
    static void
    lock_frame(KingdomsSoftwareBackend& backend, PaletteLock& lock, const FrameHooks& hooks);

    /// Restores a marked frame's background and clears the mark even on lock failure.
    ///
    /// @param[in,out] backend display and cursor state
    /// @param[in,out] lock cursor lock shared with the pointer update
    /// @param hooks display and pixel access
    static void
    unlock_frame(KingdomsSoftwareBackend& backend, PaletteLock& lock, const FrameHooks& hooks);

    /// Stores the seven words queued for a cursor update.
    ///
    /// @param[in,out] backend display with the queued cursor state
    /// @param words seven values in draw order
    static void set_pending_cursor(KingdomsSoftwareBackend& backend, std::array<uint32_t, 7> words);
};

} // namespace oa::kingdoms::present::core
