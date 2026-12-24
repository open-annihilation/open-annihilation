// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/feature.hpp"
#include "oa/kingdoms/present/model.hpp"

namespace oa::kingdoms::present::model {

void render_draw_map_feature(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> cells,
    const KingdomsFeature& type,
    std::span<const sim::features::FeatureAnimation> animations,
    int32_t x,
    int32_t z,
    const FeatureDraw& hooks
) {
    using sim::features::FeatureAnimation;
    using sim::features::picture_cursor;
    constexpr uint16_t animated = 0x0800;
    constexpr uint8_t has_shadow = 4;
    const auto width = static_cast<size_t>(game.map_tiles_x);
    if (game.map_tiles_x <= 0 || cells.size() < width + 2)
        not_implemented("feature corners");
    if (!hooks.acquire || !hooks.release)
        not_implemented("feature pictures");
    auto* ctx = hooks.context;
    hooks.acquire(ctx);
    const auto& plot = cells.front();
    const int32_t lift =
        (plot.height + cells[1].height + cells[width].height + cells[width + 1].height) >> 3;
    const auto project = [](int32_t cell, uint16_t span, int32_t view) {
        return static_cast<int32_t>(
            static_cast<uint32_t>(cell) * 16u +
            static_cast<uint32_t>(static_cast<int16_t>(span)) * 8u - static_cast<uint32_t>(view)
        );
    };
    const auto left = project(x, type.footprint_x, game.view_x);
    const auto top = static_cast<int32_t>(
        static_cast<uint32_t>(project(z, type.footprint_z, game.view_y)) -
        static_cast<uint32_t>(lift)
    );
    // Its pictures lie on the ground at its middle, at the height they are
    // raised by.
    const auto lay =
        [&](const formats::gaf::Frame* frame, uint8_t blend, int32_t mode, uint32_t alpha) {
            if (hooks.place) {
                const auto whole = [](int32_t pixels) {
                    constexpr int fraction_bits = 16;
                    return static_cast<int32_t>(static_cast<uint32_t>(pixels) << fraction_bits);
                };
                hooks.place(
                    ctx,
                    {whole(left + game.view_x), whole(lift * 2), whole(top + lift + game.view_y)}
                );
            }
            hooks.draw(ctx, frame, left, top, blend, mode, alpha);
        };
    // All the pictures of what stands go together.
    const bool stands =
        hooks.standing && type.height && !(type.flags & OA_KINGDOMS_FEATURE_ANIM_TRANS);
    const auto show = [&](const formats::gaf::Frame* frame,
                          uint8_t blend,
                          bool shadow = false,
                          int32_t mode = 0,
                          uint32_t alpha = 0) {
        if (stands)
            hooks.standing(ctx, {frame, left, top, lift * 2, blend, mode, alpha, shadow});
        else
            lay(frame, blend, mode, alpha);
    };
    const formats::gaf::Frame *shade{}, *back{}, *body{}, *front{};
    const FeatureAnimation* live{};
    if (plot.marks & animated) {
        const size_t slot = plot.back_z | (static_cast<size_t>(plot.back_x) << 8);
        if (slot >= animations.size())
            not_implemented("feature animation");
        live = &animations[slot];
        if (!(type.flags & OA_KINGDOMS_FEATURE_PICTURE)) {
            if (!hooks.model || !hooks.submit)
                not_implemented("feature model submission");
            auto [unit, definition, object] = hooks.model(ctx, live->model);
            unit.script_machine = live->model;
            object.unit = game.feature_unit;
            object.use_opacity = live->phase;
            object.silhouette = live->state;
            object.opacity = live->scale;
            object.no_shadow = (type.flags & OA_KINGDOMS_FEATURE_NO_SHADOW) != 0;
            object.is_stone = (type.flags & OA_KINGDOMS_FEATURE_STONE) != 0;
            object.stone = type.stone;
            object.is_frozen = (type.flags & OA_KINGDOMS_FEATURE_FROZEN) != 0;
            object.frozen = type.frozen;
            definition.trait_flags = (definition.trait_flags & ~OA_KINGDOMS_TRAIT_DIGGER) |
                                     (live->sink_ticks ? OA_KINGDOMS_TRAIT_DIGGER : 0u);
            unit.flags =
                (unit.flags & ~OA_KINGDOMS_UNIT_STRUCTURE) |
                ((type.flags & OA_KINGDOMS_FEATURE_BUILDING) ? OA_KINGDOMS_UNIT_STRUCTURE : 0u);
            unit.bank = live->angle_xy;
            unit.heading = live->angle_xz;
            unit.pitch = live->angle_yz;
            unit.pos_x = live->pos_x;
            unit.pos_y = live->pos_y;
            unit.pos_z = live->pos_z;
            hooks.submit(ctx, unit);
            hooks.release(ctx);
            return;
        }
        if (!hooks.current || !hooks.draw)
            not_implemented("live feature pictures");
        if (live->state) {
            if (!hooks.first || !hooks.whitened)
                not_implemented("cleared feature picture");
            const auto* picture = type.flags & OA_KINGDOMS_FEATURE_ANIMATING
                                      ? hooks.current(ctx, type.animation_cursor)
                                      : hooks.first(ctx, type.seq_name);
            if (!picture)
                not_implemented("cleared feature picture");
            constexpr double opaque = 255.0;
            const auto opacity = static_cast<int32_t>(static_cast<double>(live->scale) * opaque);
            constexpr int32_t vertex_opacity = 1;
            show(
                hooks.whitened(ctx, picture),
                0,
                false,
                vertex_opacity,
                static_cast<uint32_t>(opacity)
            );
            hooks.release(ctx);
            return;
        }
        if ((live->allow & has_shadow) && hooks.shadows)
            shade = hooks.current(ctx, picture_cursor(*live, offsetof(FeatureAnimation, pos_z)));
        if (live->back_flame.sequence)
            back = hooks.current(ctx, live->back_flame);
        if (live->front_flame.sequence)
            front = hooks.current(ctx, live->front_flame);
        body = hooks.current(ctx, picture_cursor(*live, offsetof(FeatureAnimation, model)));
    } else {
        if (!hooks.current || !hooks.first || !hooks.draw)
            not_implemented("feature pictures");
        const auto lookup = [&](oa_ref32 link, const KingdomsFeatureCursor& cursor) {
            return type.flags & OA_KINGDOMS_FEATURE_ANIMATING ? hooks.current(ctx, cursor)
                                                              : hooks.first(ctx, link);
        };
        if (type.seq_name_shadow && hooks.shadows)
            shade = lookup(type.seq_name_shadow, type.shadow_cursor);
        if (type.seq_name)
            body = lookup(type.seq_name, type.animation_cursor);
    }
    if (shade && !(type.flags & OA_KINGDOMS_FEATURE_NO_SHADOW))
        show(shade, (type.flags & OA_KINGDOMS_FEATURE_SHAD_TRANS) != 0, true);
    if (back)
        show(back, 1);
    if (body)
        show(body, (type.flags & OA_KINGDOMS_FEATURE_ANIM_TRANS) != 0);
    if (front)
        show(front, 1);
    if (live) {
        if (!hooks.state)
            not_implemented("feature drawing state");
        const auto device = hooks.acquire(ctx);
        hooks.state(ctx, device, 5);
        if (live->effect) {
            if (!hooks.effect)
                not_implemented("feature attached effect");
            hooks.effect(ctx, live->effect);
        }
        hooks.release(ctx);
    }
    hooks.release(ctx);
}

formats::gaf::Frame whitened_frame(const formats::gaf::Frame& frame) {
    using formats::gaf::PixelFormat;
    constexpr uint8_t white = 0xff;
    const bool paletted = frame.pixel_format == PixelFormat::index8 ||
                          frame.pixel_format == PixelFormat::index8_rows ||
                          frame.pixel_format == PixelFormat::index8_runs;
    const auto size = static_cast<std::size_t>(frame.width) * frame.height;
    if (!frame.layers.empty() || !paletted || frame.pixels.size() != size ||
        frame.coverage.size() != size)
        not_implemented("cleared feature frame");
    formats::gaf::Frame copy = frame;
    const uint8_t key = frame.transparency_index;
    for (std::size_t i = 0; i < size; ++i) {
        const bool drawn = frame.coverage[i] != 0 && frame.pixels[i] != key;
        copy.pixels[i] = drawn ? white : key;
        copy.coverage[i] = drawn ? 1 : 0;
    }
    return copy;
}

} // namespace oa::kingdoms::present::model
