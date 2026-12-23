// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/object_pictures.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/extended.hpp"
#include "oa/kingdoms/present/model.hpp"
#include "oa/kingdoms/present/core/render_core_14.hpp"
#include "oa/present/drawing/planes.hpp"
#include "oa/present/model_pipeline.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <new>

namespace oa::kingdoms::present::model {

namespace math = oa::base::game_math;
namespace cache = sim::core::cache;

void render_copy_model_depth(
    const KingdomsModelObject& model,
    std::span<const uint8_t> source,
    std::span<uint8_t> destination
) {
    const auto& a = model.first_surface;
    const auto& b = model.second_surface;
    const auto left = std::max<int32_t>(int32_t(a.left), int32_t(b.left));
    const auto top = std::max<int32_t>(int32_t(a.top), int32_t(b.top));
    const auto right = std::min<int32_t>(int32_t(a.right), int32_t(b.right));
    const auto bottom = std::min<int32_t>(int32_t(a.bottom), int32_t(b.bottom));
    if (left >= right || top >= bottom)
        return;
    const auto index = [&](const KingdomsModelLayer& layer, int32_t row) {
        return static_cast<size_t>(uint32_t(row) - uint32_t(layer.top)) *
                   static_cast<uint32_t>(layer.picture_width) +
               (uint32_t(left) - uint32_t(layer.left));
    };
    const auto width = uint32_t(right) - uint32_t(left);
    const auto fits = [&](const KingdomsModelLayer& layer, size_t size) {
        const auto end = index(layer, bottom - 1) + width;
        return end <= size &&
               end <= uint64_t(uint32_t(layer.picture_width)) * uint32_t(layer.picture_height) + 1;
    };
    if (!fits(a, source.size()) || !fits(b, destination.size()))
        return;
    for (auto y = top; y < bottom; ++y)
        std::memcpy(destination.data() + index(b, y), source.data() + index(a, y), width);
}

void initialize_object_pictures(ObjectPictureRecord& record) noexcept {
    record = {};
    constexpr double step = 0.015625;
    constexpr double half_turn = 3.1415927;
    constexpr double amplitude = 64.0;
    for (int32_t i = 0; i < 256; ++i) {
        const auto angle = static_cast<double>(i) * step * half_turn;
        const auto sine = math::sine_cosine(angle).sine;
        record.shimmer[i] = math::truncate_low32(math::to_double(sine) * amplitude);
    }
}

void ui_hud_submit_overlay_quad(
    KingdomsModelLayer& layer,
    const core::Picture* image,
    core::PicturePoint at,
    uint32_t alpha,
    bool filter,
    const core::HandlerDrawHooks& draw,
    const core::PictureTiles& tiles
) {
    if (!draw.holder || !draw.acquire || !draw.leave)
        not_implemented("model picture renderer");
    auto* context = draw.context;
    const auto backend = draw.acquire(context, draw.holder(context));
    if (layer.resource) {
        if (!image)
            not_implemented("cached model image");
        const auto w = layer.uploaded_width;
        const auto h = layer.uploaded_height;
        const auto colour = (alpha << 24) | 0xffffffu;
        const auto origin = [&](uint32_t scale) -> core::PicturePoint {
            return {
                static_cast<int32_t>(uint32_t(at.x) - scale * image->origin_x),
                static_cast<int32_t>(uint32_t(at.y) - scale * image->origin_y)
            };
        };
        if (w < layer.picture_width || h < layer.picture_height) {
            core::render_picture_tiles(
                draw,
                backend,
                {layer.resource, w, h},
                tiles,
                origin(1),
                layer.width,
                layer.height,
                colour,
                image,
                layer.detail_divisor > 1
            );
        } else {
            if (!layer.detail_divisor)
                layer.detail_divisor = 1;
            const uint32_t scale = layer.detail_divisor;
            const auto start = origin(scale);
            const int32_t right = static_cast<int32_t>(uint32_t(start.x) + scale * layer.width);
            const int32_t bottom = static_cast<int32_t>(uint32_t(start.y) + scale * layer.height);
            const auto quad = core::picture_quad(
                static_cast<float>(start.x),
                static_cast<float>(start.y),
                static_cast<float>(right),
                static_cast<float>(bottom),
                colour,
                static_cast<float>(double(layer.width) / w),
                static_cast<float>(double(layer.height) / h)
            );
            core::submit_picture_quad(draw, backend, layer.resource, quad, scale > 1 && filter);
        }
    }
    draw.leave(context, draw.holder(context));
}

namespace {
/// The cache owns the packed picture and its contiguous first plane.
std::span<uint8_t> model_plane(const core::Picture& image, const core::PictureAccess& access) {
    if (!image.width || !image.height)
        return {};
    if (!access.resolve)
        not_implemented("model picture plane");
    auto* pixels = access.pixels(image);
    if (!pixels)
        not_implemented("model picture pixels");
    return {pixels, size_t(image.width) * image.height};
}

/// Both kinds of model colouring preserve the transparent key.
void recolour(const core::Picture& image, const core::PictureAccess& access, auto index) {
    const auto pixels = model_plane(image, access);
    if (pixels.empty())
        return;
    auto* pixel = pixels.data();
    for (uint32_t y = 0; y < image.height; ++y)
        for (uint32_t x = 0; x < image.width; ++x, ++pixel)
            if (*pixel != image.key)
                *pixel = index(x, y);
}
} // namespace

void render_model_silhouette(
    const core::Picture& image, uint8_t colour, const core::PictureAccess& access
) {
    recolour(image, access, [colour](uint32_t, uint32_t) { return colour; });
}

bool render_pack_model_picture(
    const core::Picture& image, const core::PictureAccess& access, std::span<uint8_t> scratch
) {
    constexpr size_t max_run = 255;
    constexpr size_t extended_length = 128;
    // The model encoder builds each packet in a 1024-byte row buffer.
    std::array<uint8_t, 1024> row;
    const auto pixels = model_plane(image, access);
    size_t written = 0;
    for (size_t y = 0; y < image.height; ++y) {
        const auto line = pixels.subspan(y * image.width, image.width);
        size_t used = 0;
        size_t x = 0;
        while (x < line.size()) {
            const auto start = x;
            while (x < line.size() && x - start < max_run && line[x] == image.key)
                ++x;
            if (x == line.size())
                break;
            const auto literal = x;
            while (x < line.size() && x - literal < max_run && line[x] != image.key)
                ++x;
            const auto count = x - literal;
            if (used + 2 + count > row.size())
                not_implemented("model picture row capacity");
            row[used++] = static_cast<uint8_t>(literal - start);
            row[used++] = static_cast<uint8_t>(count);
            std::memcpy(row.data() + used, line.data() + literal, count);
            used += count;
        }
        const size_t prefix = used >= extended_length ? 2 : 1;
        if (written + prefix + used > scratch.size())
            not_implemented("model picture packing tile");
        if (prefix == 2)
            scratch[written++] = static_cast<uint8_t>((used >> 8) | extended_length);
        scratch[written++] = static_cast<uint8_t>(used);
        std::memcpy(scratch.data() + written, row.data(), used);
        written += used;
    }
    if (written >= pixels.size())
        return false;
    std::memcpy(pixels.data(), scratch.data(), written);
    return true;
}

void render_unpack_model_picture(
    std::span<const uint8_t> packed, uint8_t key, int32_t width, std::span<uint8_t> pixels
) {
    constexpr uint8_t extended_length = 128;
    std::ranges::fill(pixels, key);
    std::size_t read = 0;
    const auto next = [&]() -> std::size_t {
        if (read == packed.size())
            not_implemented("packed model picture rows");
        return packed[read++];
    };
    for (auto rest = pixels; !rest.empty(); rest = rest.subspan(static_cast<std::size_t>(width))) {
        auto used = next();
        if (used & extended_length)
            used = (used & (extended_length - 1u)) << 8 | next();
        const auto row = rest.first(static_cast<std::size_t>(width));
        const auto end = read + used;
        for (std::size_t x = 0; read < end;) {
            x += next();
            const auto count = next();
            if (count > row.size() - std::min(x, row.size()) || count > packed.size() - read)
                not_implemented("packed model picture run");
            std::copy_n(packed.data() + read, count, row.data() + x);
            read += count;
            x += count;
        }
    }
}

void render_build_shimmer(
    const ObjectPictureRecord& record,
    const core::Picture* picture,
    uint32_t tick,
    const core::PictureAccess& access
) {
    if (!picture)
        return;
    const auto wave = [&](uint32_t phase) {
        return static_cast<uint32_t>(record.shimmer[phase & 255u]);
    };
    recolour(*picture, access, [&](uint32_t x, uint32_t y) {
        const auto column = wave((tick + x) >> 1);
        const auto colour = wave(column + y) + wave(wave(y) + x) + (tick >> 2);
        return static_cast<uint8_t>((colour & 127u) + 32u);
    });
}

namespace {
/// Both cache requests keep the header and all planes inside the same block.
int32_t allocate_layer(
    ObjectPictures& owner, oa_ref32& slot, oa_ref32 name, int32_t width, int32_t height, bool second
) {
    constexpr auto limit =
        std::numeric_limits<int32_t>::max() - sizeof(core::Picture) - sizeof(cache::CacheBlock);
    const auto area = uint64_t(uint32_t(width)) * uint32_t(height);
    const auto planes = second ? 2u : 1u;
    if (area > limit / planes) {
        slot = 0;
        return 0;
    }
    const auto size = static_cast<int32_t>(sizeof(core::Picture) + area * planes);
    const auto carved = cache::sim_carve_cache_block(owner.memory, slot, name, size);
    owner.record.cursor = owner.record.base + static_cast<uint32_t>(owner.memory.cursor);
    if (!carved || !slot)
        return 0;
    auto& image = *new (owner.memory.base + slot) core::Picture{};
    const auto pixels = slot + static_cast<oa_ref32>(sizeof(image));
    if (second) {
        oa::present::drawing::create_two_planes(image, width, height, [&](size_t) {
            return pixels;
        });
        std::memset(owner.memory.base + image.aux, 0, static_cast<size_t>(area));
    } else {
        image.width = static_cast<uint16_t>(width);
        image.height = static_cast<uint16_t>(height);
        image.data = pixels;
    }
    image.key = model_image_key;
    std::memset(owner.memory.base + image.data, image.key, static_cast<size_t>(area));
    return 1;
}
} // namespace

int32_t ui_hud_alloc_filled_plane(
    ObjectPictures& owner, oa_ref32& slot, oa_ref32 name, int32_t width, int32_t height
) {
    return allocate_layer(owner, slot, name, width, height, false);
}

int32_t ui_hud_alloc_two_planes(
    ObjectPictures& owner, oa_ref32& slot, oa_ref32 name, int32_t width, int32_t height
) {
    return allocate_layer(owner, slot, name, width, height, true);
}

core::Picture& render_size_model_layer(
    ObjectPictures& owner,
    KingdomsModelLayer& layer,
    oa_ref32 name,
    const core::PictureRect& rect,
    uint8_t two,
    oa_ref32 tile,
    const core::HandlerDrawHooks& draw,
    const core::PictureAccess& pixels
) {
    constexpr int32_t limit = 512;
    layer.width = static_cast<int32_t>(uint32_t(rect.x2) - uint32_t(rect.x1));
    layer.height = static_cast<int32_t>(uint32_t(rect.y2) - uint32_t(rect.y1));
    int32_t w{}, h{};
    core::render_round_surface_extent(draw, layer.width, layer.height, w, h);
    layer.texture_width = std::min(w, limit);
    layer.texture_height = std::min(h, limit);
    const bool tiled = layer.width > layer.texture_width || layer.height > layer.texture_height;
    const auto allocate = two ? ui_hud_alloc_two_planes : ui_hud_alloc_filled_plane;
    auto ref = layer.picture;
    const auto made = allocate(
        owner,
        ref,
        name,
        tiled ? layer.width : layer.texture_width,
        tiled ? layer.height : layer.texture_height
    );
    layer.picture = ref;
    if (!made)
        not_implemented("model picture cache exhausted");
    auto& image = *reinterpret_cast<core::Picture*>(owner.memory.base + ref);
    layer.picture_width = image.width;
    layer.picture_height = image.height;
    image.origin_x = static_cast<int16_t>(0u - uint32_t(rect.x1));
    image.origin_y = static_cast<int16_t>(0u - uint32_t(rect.y1));
    if (tiled) {
        layer.pixels = tile;
    } else {
        if (!pixels.refer)
            not_implemented("model picture references");
        layer.pixels = pixels.refer(pixels.context, owner.memory.base + image.data);
    }
    return image;
}

void render_alloc_two_plane_picture(
    core::Picture& picture, std::unique_ptr<uint8_t[]>& pixels, int32_t width, int32_t height
) {
    const auto key = picture.key;
    picture = {};
    picture.key = key;
    pixels.reset();
    constexpr auto maximum = std::numeric_limits<uint16_t>::max();
    constexpr auto limit = (std::numeric_limits<uint32_t>::max() - sizeof(core::Picture)) / 2;
    std::size_t plane = 0;
    if (!oa::present::model_pipeline::two_plane_size(width, height, maximum, limit, plane))
        return;
    oa::present::drawing::create_two_planes(picture, width, height, [&](std::size_t count) {
        pixels.reset(new (std::nothrow) uint8_t[count]);
        return oa_ref32{1};
    });
    if (!pixels)
        picture = {};
}

bool ui_hud_bind_composite_buffer(ObjectPictures& owner, uint32_t capacity) {
    if (capacity < sizeof(cache::CacheBlock) ||
        capacity > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
        return false;
    owner.blocks.reset(new (std::nothrow) uint8_t[capacity]);
    if (!owner.blocks)
        return false;
    const cache::CacheBlock first{0, static_cast<int32_t>(capacity)};
    std::memcpy(owner.blocks.get(), &first, sizeof first);
    owner.memory.capacity = first.bytes;
    owner.memory.base = owner.blocks.get();
    owner.memory.cursor = 0;
    owner.memory.held = 0;
    owner.record.capacity = first.bytes;
    owner.record.base = 1;
    owner.record.cursor = 1;
    owner.record.held = 0;
    constexpr int32_t side = 1024;
    render_alloc_two_plane_picture(owner.picture, owner.planes, side, side);
    if (!owner.planes)
        return false;
    owner.picture.key = model_image_key;
    owner.record.composite = 1;
    return true;
}

uint32_t object_picture_bytes(int32_t width, int32_t height, float scale) noexcept {
    constexpr double bytes_per_pixel = -20.0;
    constexpr uint32_t page_mask = 4095;
    const auto area =
        static_cast<int32_t>(static_cast<uint32_t>(width) * static_cast<uint32_t>(height));
    const auto base_bytes = math::truncate_low32(static_cast<double>(area) * bytes_per_pixel);
    const auto scaled = math::truncate_low32(static_cast<double>(base_bytes) * scale);
    return (page_mask - static_cast<uint32_t>(scaled)) & ~page_mask;
}

bool resize_object_pictures(ObjectPictures& owner, int32_t width, int32_t height, float scale) {
    cache::sim_rebuild_object_cache(owner.memory);
    owner.planes.reset();
    owner.picture = {};
    owner.record.composite = 0;
    owner.blocks.reset();
    owner.memory.base = nullptr;
    owner.memory.capacity = 0;
    owner.memory.cursor = 0;
    owner.record.base = 0;
    owner.record.capacity = 0;
    owner.record.cursor = 0;
    owner.record.held = 0;
    return ui_hud_bind_composite_buffer(owner, object_picture_bytes(width, height, scale));
}

} // namespace oa::kingdoms::present::model
