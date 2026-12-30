// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"

#include <memory>

namespace oa::kingdoms::present::model {

#pragma pack(push, 1)

/// The picture cache starts with the four words of the circular block manager.
struct ObjectPictureRecord {
    int32_t capacity{};
    oa_ref32 base{};
    oa_ref32 cursor{};
    oa_ref32 held{};
    int32_t shimmer[256]{};
    oa_ref32 composite{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ObjectPictureRecord, 0x414);
OA_ASSERT_OFFSET(ObjectPictureRecord, capacity, 0x0);
OA_ASSERT_OFFSET(ObjectPictureRecord, base, 0x4);
OA_ASSERT_OFFSET(ObjectPictureRecord, cursor, 0x8);
OA_ASSERT_OFFSET(ObjectPictureRecord, held, 0xc);
OA_ASSERT_OFFSET(ObjectPictureRecord, shimmer, 0x10);
OA_ASSERT_OFFSET(ObjectPictureRecord, composite, 0x410);

/// The first slot names the start of each storage area. Picture data and aux
/// are one-based positions relative to the first byte in the two planes.
struct ObjectPictures {
    ObjectPictureRecord record{};
    sim::core::cache::ObjectCache memory{};
    std::unique_ptr<uint8_t[]> blocks{};
    core::Picture picture{};
    std::unique_ptr<uint8_t[]> planes{};
};

/// Submits a cached model layer, uploading oversized pictures a tile at a time.
/// @param[in,out] layer device texture and dimensions, with scale normalized on a direct draw
/// @param image resolved layer picture, unused for a missing texture
/// @param at screen position of the hotspot
/// @param alpha vertex opacity
/// @param filter user preference for scaled direct draws
/// @param draw current match display
/// @param tiles cache plane resolver and the device's shared upload tile
void ui_hud_submit_overlay_quad(
    KingdomsModelLayer& layer,
    const core::Picture* image,
    core::PicturePoint at,
    uint32_t alpha,
    bool filter,
    const core::HandlerDrawHooks& draw,
    const core::PictureTiles& tiles
);

/// Copies the first layer's depths into the overlapping part of the second.
/// Rectangles are relative to the unit origin, with exclusive right and bottom.
/// @param model both layer extents and the two picture pitches
/// @param source first picture's auxiliary plane
/// @param destination second picture's auxiliary plane
void render_copy_model_depth(
    const KingdomsModelObject& model,
    std::span<const uint8_t> source,
    std::span<uint8_t> destination
);

/// Constructs an empty cache before the first resize.
/// @param[out] record receives two cycles of the construction shimmer
void initialize_object_pictures(ObjectPictureRecord& record) noexcept;

/// Fills the visible pixels of a cached unit with one index.
/// @param image cached picture with its transparent key
/// @param colour replacement index
/// @param access match picture storage
void render_model_silhouette(
    const core::Picture& image, uint8_t colour, const core::PictureAccess& access
);

/// Tries alternating transparent and literal runs for the software device.
/// @param image cached picture to compress in place
/// @param access match picture storage
/// @param[out] scratch shared match tile, overwritten even when the picture stays unpacked
/// @return true only when the packed rows replaced the first plane
[[nodiscard]] bool render_pack_model_picture(
    const core::Picture& image, const core::PictureAccess& access, std::span<uint8_t> scratch
);

/// Reads the rows render_pack_model_picture wrote.
/// @param packed the rows
/// @param key index of a pixel no row holds
/// @param width columns in a row
/// @param[out] pixels every pixel, a row after another
void render_unpack_model_picture(
    std::span<const uint8_t> packed, uint8_t key, int32_t width, std::span<uint8_t> pixels
);

/// Recolours the nontransparent pixels in the unit's construction layer.
/// @param cache construction wave table
/// @param picture optional picture whose first plane receives the colour indices
/// @param tick simulation time
/// @param access match picture storage
void render_build_shimmer(
    const ObjectPictureRecord& cache,
    const core::Picture* picture,
    uint32_t tick,
    const core::PictureAccess& access
);

/// Allocates a keyed layer in the model cache and fills it with the transparent index.
/// @param[in,out] owner match cache with its live slot resolver
/// @param[in,out] slot distance of the layer's picture from the block store
/// @param name owner reference used to clear the slot on eviction
/// @param width columns per row
/// @param height rows per plane
/// @return one for a live picture, zero on allocation failure
[[nodiscard]] int32_t ui_hud_alloc_filled_plane(
    ObjectPictures& owner, oa_ref32& slot, oa_ref32 name, int32_t width, int32_t height
);

/// Allocates a keyed layer as above with a second, zero-filled plane.
/// @return one for a live picture, zero on allocation failure
[[nodiscard]] int32_t ui_hud_alloc_two_planes(
    ObjectPictures& owner, oa_ref32& slot, oa_ref32 name, int32_t width, int32_t height
);

/// Sizes a model texture and allocates a full picture, even for a tiled draw.
/// @param[in,out] owner active match cache
/// @param[in,out] layer picture, dimensions and source pixels for upload
/// @param name reference to the layer's picture slot for cache eviction
/// @param rect measured bounds in screen pixels
/// @param two nonzero for a picture with a second plane
/// @param tile match tile storage used for pictures larger than the texture limit
/// @param draw active device supplying texture limits
/// @param pixels display registry for borrowed cache pixels
/// @return the picture in the cache with its hotspot set
core::Picture& render_size_model_layer(
    ObjectPictures& owner,
    KingdomsModelLayer& layer,
    oa_ref32 name,
    const core::PictureRect& rect,
    uint8_t two,
    oa_ref32 tile,
    const core::HandlerDrawHooks& draw,
    const core::PictureAccess& pixels
);

/// Allocates two equal planes and preserves the key of the supplied header.
/// @param[in,out] picture sprite header
/// @param[out] pixels pixel storage for both planes
/// @param width columns in one plane
/// @param height rows in one plane
void render_alloc_two_plane_picture(
    core::Picture& picture, std::unique_ptr<uint8_t[]>& pixels, int32_t width, int32_t height
);

/// Opens a fresh cache block and the two-plane compositing picture.
/// @param[in,out] owner stores the initial block, record and compositing picture
/// @param capacity bytes in the circular block buffer
/// @return true when both allocations succeeded
bool ui_hud_bind_composite_buffer(ObjectPictures& owner, uint32_t capacity);

/// Computes the display-dependent cache size rounded up to a page.
/// @param width client width in pixels
/// @param height client height in pixels
/// @param scale object cache scale
/// @return number of bytes requested
[[nodiscard]] uint32_t object_picture_bytes(int32_t width, int32_t height, float scale) noexcept;

/// Clears references held by the old cache before replacing both buffers.
/// @param[in,out] owner the live match cache with its owner-slot resolver
/// @param width client width in pixels
/// @param height client height in pixels
/// @param scale object cache scale
/// @return false on an invalid size or failed allocation
[[nodiscard]] bool
resize_object_pictures(ObjectPictures& owner, int32_t width, int32_t height, float scale);

} // namespace oa::kingdoms::present::model
