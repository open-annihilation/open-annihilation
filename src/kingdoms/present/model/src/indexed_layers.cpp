// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/indexed_layers.hpp"
#include "oa/kingdoms/present/model.hpp"
#include "oa/kingdoms/present/core/scaled_pictures.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"

#include <cstring>

namespace oa::kingdoms::present::model {

oa_ref32 IndexedLayers::acquire() const {
    if (!draw.acquire || !draw.holder || !draw.leave)
        not_implemented("model drawing device");
    return draw.acquire(draw.context, draw.holder(draw.context));
}

void IndexedLayers::leave() const {
    draw.leave(draw.context, draw.holder(draw.context));
}

int32_t IndexedLayers::query(oa_ref32 device, int32_t selector) const {
    if (!draw.query_value)
        not_implemented("model texture capability");
    return draw.query_value(draw.context, device, selector);
}

void IndexedLayers::state(oa_ref32 device, int32_t mode) const {
    if (!draw.set_state)
        not_implemented("model blend state");
    draw.set_state(draw.context, device, mode);
}

void IndexedLayers::shadow() {
    render_build_model_shadow(*this, scene.layers);
}

void IndexedLayers::layer(bool cached, int32_t detail) {
    ui_hud_draw_overlay_layer(*this, scene.layers, cached, detail);
}

void IndexedLayers::bounds(int32_t detail) const {
    core::PictureRect first{}, second{};
    measure(first, second, detail, false);
    const auto store = [](KingdomsModelLayer& layer, core::PictureRect box) {
        layer.left = box.x1;
        layer.top = box.y1;
        layer.right = box.x2;
        layer.bottom = box.y2;
    };
    store(pose.state.object.first_surface, first);
    store(pose.state.object.second_surface, second);
}

void IndexedLayers::measure(
    core::PictureRect& first, core::PictureRect& second, int32_t detail, bool caster
) const {
    render_measure_model_layers(
        {pose.state, pose.geometry.pieces()}, first, second, detail, caster
    );
}

void IndexedLayers::size(KingdomsModelLayer& target, const core::PictureRect& rect) const {
    const auto offset = reinterpret_cast<const uint8_t*>(&target) -
                        reinterpret_cast<const uint8_t*>(&pose.state.object);
    const auto slot = owner + static_cast<oa_ref32>(offset + offsetof(KingdomsModelLayer, picture));
    const auto& pixels = pose.pixels;
    const auto tile = tiles.tile.empty() ? 0 : pixels.refer(pixels.context, tiles.tile.data());
    render_size_model_layer(cache, target, slot, rect, 1, tile, draw, pixels);
}

core::Picture IndexedLayers::picture(const KingdomsModelLayer& target) const {
    const auto& pixels = pose.pixels;
    if (!target.picture || !pixels.refer || !pixels.resolve)
        not_implemented("model layer picture");
    auto image = *reinterpret_cast<const core::Picture*>(cache.memory.base + target.picture);
    image.data = pixels.refer(pixels.context, cache.memory.base + image.data);
    image.aux = pixels.refer(pixels.context, cache.memory.base + image.aux);
    return image;
}

void IndexedLayers::project(const KingdomsModelLayer& target) const {
    auto image = picture(target);
    ui_hud_project_overlay_point(image, pose);
}

void IndexedLayers::mesh(
    const KingdomsModelLayer& target, uint8_t seat, bool lit, bool cached
) const {
    if (seat != scene.layers.unit.seat_byte)
        not_implemented("model team");
    auto image = picture(target);
    ui_hud_build_overlay_mesh(image, pose, lit, cached);
}

void IndexedLayers::copy_depth() const {
    const auto& object = pose.state.object;
    const auto depth = [&](const KingdomsModelLayer& layer) -> std::span<uint8_t> {
        const auto image = picture(layer);
        return {
            pose.pixels.resolve(pose.pixels.context, image.aux), size_t(image.width) * image.height
        };
    };
    render_copy_model_depth(object, depth(object.first_surface), depth(object.second_surface));
}

void IndexedLayers::copy_shimmer() const {
    const auto& object = pose.state.object;
    const auto first = picture(object.first_surface);
    const auto copy = picture(object.build_shimmer);
    const auto count = size_t(first.width) * first.height;
    if (count > size_t(copy.width) * copy.height)
        not_implemented("model construction picture size");
    std::memcpy(pose.pixels.pixels(copy), pose.pixels.pixels(first), count);
}

void IndexedLayers::shimmer(const KingdomsModelLayer& target, uint32_t tick) const {
    // A unit being built has no picture while none of its body is shown yet.
    if (!target.picture)
        return;
    const auto image = picture(target);
    render_build_shimmer(cache.record, &image, tick, pose.pixels);
}

void IndexedLayers::mask(const KingdomsModelLayer& target, uint8_t value) const {
    render_model_silhouette(picture(target), value, pose.pixels);
}

void IndexedLayers::tint(const KingdomsModelLayer& target, uint8_t threshold) const {
    auto image = picture(target);
    core::CursorDisplay display{};
    display.blue = blue;
    if (!blue)
        not_implemented("model underwater table");
    core::render_remap_picture(&image, threshold, pose.pixels, display);
}

void IndexedLayers::erase(const KingdomsModelLayer& target, uint8_t threshold) const {
    core::render_write_picture_key(picture(target), threshold, pose.pixels);
}

bool IndexedLayers::pack(const KingdomsModelLayer& target) const {
    return render_pack_model_picture(picture(target), pose.pixels, tiles.tile);
}

void IndexedLayers::bind(KingdomsModelLayer& target, oa_ref32 palette, bool packed) const {
    if (!target.picture)
        return;
    if (!upload)
        not_implemented("model layer upload");
    upload(context, target, palette, packed);
}

void IndexedLayers::quad(KingdomsModelLayer& target, core::PicturePoint at, uint8_t alpha) const {
    const auto image = picture(target);
    ui_hud_submit_overlay_quad(target, &image, at, alpha, scene.filter, draw, tiles);
}

} // namespace oa::kingdoms::present::model
