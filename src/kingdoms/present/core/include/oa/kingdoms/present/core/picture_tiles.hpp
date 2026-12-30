// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/core/interface_drawing.hpp"

namespace oa::kingdoms::present::core {

#pragma pack(push, 1)

/// The binding on a loaded picture. Oversize pictures keep the source surface
/// and share one writable tile across uploads.
struct PictureTexture {
    oa_ref32 handle{};
    int32_t width{};
    int32_t height{};
    oa_ref32 source{};
    uint8_t owns_texture{}; ///< Shared bindings leave release to the first picture.
};

#pragma pack(pop)

OA_ASSERT_SIZE(PictureTexture, 17);
OA_ASSERT_OFFSET(PictureTexture, handle, 0);
OA_ASSERT_OFFSET(PictureTexture, width, 4);
OA_ASSERT_OFFSET(PictureTexture, height, 8);
OA_ASSERT_OFFSET(PictureTexture, source, 12);
OA_ASSERT_OFFSET(PictureTexture, owns_texture, 16);

/// The active device's shared scratch plane and indexed picture storage.
struct PictureTiles {
    void* context{};
    /// Resolves the source surface of a tiled picture.
    const PictureSurface& (*picture)(void*, oa_ref32){};
    /// Returns its tightly packed source rows.
    std::span<const uint8_t> (*pixels)(void*, oa_ref32){};
    /// Uploads the tile before the next draw.
    void (*refresh)(void*, oa_ref32 backend, oa_ref32 handle){};
    std::span<uint8_t> tile{};
};

/// @param left first column
/// @param top first row
/// @param right end column
/// @param bottom end row
/// @param colour diffuse colour
/// @param u horizontal texture extent
/// @param v vertical texture extent
/// @return clockwise corners beginning at the top left
[[nodiscard]] HandlerQuad
picture_quad(float left, float top, float right, float bottom, uint32_t colour, float u, float v);

/// Brackets a filtered draw with the device's sampling state changes.
/// @param draw active display
/// @param backend acquired device
/// @param handle uploaded texture
/// @param vertices clockwise corners
/// @param filter select linear filtering for this quad
void submit_picture_quad(
    const HandlerDrawHooks& draw,
    oa_ref32 backend,
    oa_ref32 handle,
    const HandlerQuad& vertices,
    bool filter
);

/// Uploads and draws an indexed picture in row order, including partial tiles.
/// @param draw active display
/// @param backend acquired device
/// @param texture source surface, tile size and handle
/// @param tiles source access, tile storage and upload operation
/// @param origin top left screen pixel
/// @param width source width and pitch in bytes
/// @param height source rows
/// @param colour diffuse colour for every vertex
/// @param model indexed model picture when the source is a cache plane
/// @param filter select filtering separately for each tile
void render_picture_tiles(
    const HandlerDrawHooks& draw,
    oa_ref32 backend,
    const PictureTexture& texture,
    const PictureTiles& tiles,
    PicturePoint origin,
    int32_t width,
    int32_t height,
    uint32_t colour,
    const Picture* model = nullptr,
    bool filter = false
);

/// Renderer and reference store shared by every layer of a picture.
struct ScenePictures {
    HandlerDrawHooks draw{};
    PictureAccess access{};
    PictureTiles tiles{};
    /// Sets the direct-colour key before drawing a keyed frame.
    void (*key)(void*, oa_ref32 backend, uint32_t colour){};
};

/// Draws a bound frame or its layers at their common hotspot.
/// @param scene device callbacks and loaded pictures
/// @param frame current frame of an animation
/// @param at screen position of the hotspot
/// @param shadow nonzero for half blending
/// @param fade low byte selects vertex opacity
/// @param alpha low byte of opacity, when enabled
/// @quirk A blended layer also selects half blending for later siblings unless fading.
void ui_hud_draw_scene_node(
    const ScenePictures& scene,
    const Picture& frame,
    PicturePoint at,
    uint8_t shadow,
    int32_t fade,
    uint32_t alpha
);

} // namespace oa::kingdoms::present::core
