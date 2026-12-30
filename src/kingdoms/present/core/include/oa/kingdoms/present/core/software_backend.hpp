// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Blending and colour keys for software picture draws.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"

#include <array>
#include <cstddef>
#include <span>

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

    /// Draws separate pairs in the colour of each second vertex.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    /// @quirk An odd count for separate lines still consumes the final partner.
    void draw_lines(std::span<const HandlerVertex> vertices, int32_t count);

    /// Joins consecutive vertices in the colour of each arrival.
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    /// @quirk The first vertex is required even for a count of zero.
    void draw_line_strip(std::span<const HandlerVertex> vertices, int32_t count);

    /// Draws points, independent pairs or a strip.
    /// @param mode one for points, two for pairs, three for a strip, otherwise ignored
    /// @param vertices screen positions in pixels and diffuse colours
    /// @param count signed number of vertices
    /// @quirk An odd count for separate lines still consumes the final partner.
    void draw_batch(int32_t mode, std::span<const HandlerVertex> vertices, int32_t count);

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

    /// Reports the software renderer's texture capabilities.
    /// @param selector texture constraint or feature to query
    /// @return zero for absent features, one for enabled features and minimum sizes, or the maximum dimension or aspect ratio
    [[nodiscard]] static int32_t query_value(int32_t selector) noexcept;
};

} // namespace oa::kingdoms::present::core
