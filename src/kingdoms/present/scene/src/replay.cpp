// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/replay.hpp"

#include "oa/kingdoms/present/scene/device_state.hpp"
#include "oa/present/effects_shared/effects.hpp"

#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

namespace oa::kingdoms::present::scene {
namespace {

using oa::present::scene::BoltDraw;
using oa::present::scene::DrawKind;
using oa::present::scene::FramePoint;
using oa::present::scene::LineDraw;
using oa::present::scene::PathPoint;
using oa::present::scene::RingDraw;
using oa::present::scene::SpriteDraw;
using oa::present::scene::SquareDraw;

/// Puts the device's blend and keys back as they were.
class StateHold {
  public:

    /// @param record the device's record
    explicit StateHold(KingdomsSoftwareBackend& record)
        : record_(record), blend_(record.blend_enabled), weighted_(record.weighted_blend),
          keyed_(record.key_enabled), index_key_(record.index_key), sample_key_(record.sample_key) {
    }

    StateHold(const StateHold&) = delete;
    StateHold& operator=(const StateHold&) = delete;

    ~StateHold() {
        record_.blend_enabled = blend_;
        record_.weighted_blend = weighted_;
        record_.key_enabled = keyed_;
        record_.index_key = index_key_;
        record_.sample_key = sample_key_;
    }

  private:

    KingdomsSoftwareBackend& record_;
    decltype(KingdomsSoftwareBackend::blend_enabled) blend_;
    decltype(KingdomsSoftwareBackend::weighted_blend) weighted_;
    decltype(KingdomsSoftwareBackend::key_enabled) keyed_;
    decltype(KingdomsSoftwareBackend::index_key) index_key_;
    decltype(KingdomsSoftwareBackend::sample_key) sample_key_;
};

/// A device and the textures its rectangles name.
struct Replay {
    core::SoftwareBackend& backend;
    const DevicePictures& pictures;
    bool isolate{}; ///< what would mix covers instead
    KingdomsDrawHolder holder{0, 0, 1};

    void quad(const DeviceQuad& command) const {
        auto& record = backend.record;
        record.blend_enabled = isolate ? 0 : command.blend;
        record.weighted_blend = isolate ? 0 : command.weighted;
        record.key_enabled = command.keyed;
        record.index_key = command.index_key;
        record.sample_key = command.sample_key;
        if (command.texture)
            backend.blit_sprite(
                pictures.texture(pictures.context, command.texture), command.vertices
            );
        else
            backend.fill_span(command.vertices);
    }

    /// Draws the leaf through the walk that recorded it, in the blend that
    /// walk settled.
    void sprite(const SpriteDraw& draw, bool half) {
        auto scene = device_scene<Replay>(*this);
        scene.draw.blit_sprite =
            [](void* context, oa_ref32, oa_ref32 texture, const core::HandlerQuad& corners) {
                const auto& current = *static_cast<const Replay*>(context);
                const auto& store = current.pictures;
                current.backend.blit_sprite(store.texture(store.context, texture), corners);
            };
        // The device has no texture stage, and draws nothing for a fan.
        scene.draw.bind = [](void*, oa_ref32, int32_t, oa_ref32) {};
        scene.draw.lines = [](void* context,
                              oa_ref32,
                              int32_t primitive,
                              std::span<const core::HandlerVertex> corners) {
            static_cast<const Replay*>(context)->backend.draw_batch(
                primitive, corners, static_cast<int32_t>(corners.size())
            );
        };
        if (draw.frame)
            backend.record.sample_key = uncovered_sample;
        core::ui_hud_draw_scene_node(
            scene,
            *leaf_of(draw).bound,
            {draw.place.x, draw.place.y},
            half && !isolate,
            draw.opacity.has_value() && !isolate,
            draw.opacity.value_or(0)
        );
    }

    void line(const LineDraw& draw) const {
        backend.draw_line(draw.x0, draw.y0, draw.x1, draw.y1, pack_colour(draw.color, draw.marked));
    }

    /// Draws a ring's lines, a pair of its points each.
    void ring(std::span<const PathPoint> path, const RingDraw& draw) const {
        const auto points = path.subspan(draw.first, draw.count);
        const auto colour = pack_colour(draw.color, draw.marked);
        for (std::size_t i = 1; i < points.size(); i += 2) {
            const auto& from = points[i - 1].place;
            const auto& to = points[i].place;
            backend.draw_line(from.x, from.y, to.x, to.y, colour);
        }
    }

    /// Draws a bolt's steps, five lines each.
    void bolt(std::span<const PathPoint> path, const BoltDraw& draw) const {
        oa::present::effects::draw_bolt(
            path.subspan(draw.first, draw.count),
            draw.inner,
            draw.middle,
            draw.outer,
            [&](FramePoint from, FramePoint to, const oa::present::scene::Rgb& colour) {
                backend.draw_line(from.x, from.y, to.x, to.y, pack_colour(colour, draw.marked));
            }
        );
    }

    void point(const SquareDraw& draw) const {
        core::HandlerVertex vertex{};
        vertex.x = static_cast<float>(draw.left);
        vertex.y = static_cast<float>(draw.top);
        vertex.colour = (draw.marked ? 0xff000000u : 0u) | uint32_t{draw.color[0]} << 16 |
                        uint32_t{draw.color[1]} << 8 | draw.color[2];
        backend.plot_points({&vertex, 1}, 1);
    }
};

/// What a draw does to the pixels it reaches.
enum class Mix : uint8_t { cover, half, weighted, faded_tile };

/// Finds which pixels a draw reaches, by drawing it without its mix over two
/// clears: a pixel that comes out the same over both is the draw's own.
class Tracer {
  public:

    /// @param map what is found goes here
    /// @param backend the device the frame is drawn on, whose clip and
    ///     textures the draws keep
    /// @param pictures the match's textures
    Tracer(BlendMap& map, const core::SoftwareBackend& backend, const DevicePictures& pictures)
        : map_(map), from_(backend), pictures_(pictures), dark_(cleared(backend.frame)),
          light_(cleared(backend.frame)) {}

    /// Notes one draw.
    ///
    /// @param mix what it does
    /// @param under what it leaves on a pixel it covers
    /// @param pair_left the first column of the pairs a faded tile is shaded
    ///     in; none where the device shades each pixel by itself
    /// @param draw draws it on the device it is given
    template <class Draw>
    void
    note(Mix mix, const BlendMap::Pixel& under, std::optional<int32_t> pair_left, Draw&& draw) {
        paint(dark_, dark_clear, draw);
        paint(light_, light_clear, draw);
        for (int32_t y = dark_.clip_top(); y < dark_.clip_bottom(); ++y) {
            const auto row = static_cast<std::ptrdiff_t>(y) * dark_.stride();
            for (int32_t x = dark_.clip_left(); x < dark_.clip_right(); ++x) {
                if (dark_.pixels()[row + x] != light_.pixels()[row + x])
                    continue;
                auto& pixel =
                    map_.pixels
                        [static_cast<std::size_t>(y) * static_cast<std::size_t>(map_.width) +
                         static_cast<std::size_t>(x)];
                switch (mix) {
                case Mix::cover:
                    pixel = under;
                    break;
                case Mix::half:
                    ++pixel.half;
                    pixel.mesh = pixel.mesh || under.mesh;
                    break;
                case Mix::weighted:
                    ++pixel.weighted;
                    pixel.mesh = pixel.mesh || under.mesh;
                    break;
                case Mix::faded_tile:
                    pixel.faded_tile = true;
                    pixel.pair_first = pair_left && (x - *pair_left) % 2 == 0;
                    break;
                }
            }
        }
    }

    /// Notes a draw made of lines, which cover what they reach.
    ///
    /// @param draw draws it on the device it is given
    template <class Draw>
    void lines(Draw&& draw) {
        BlendMap::Pixel under{};
        under.line = true;
        note(Mix::cover, under, {}, draw);
    }

    /// Notes a rectangle.
    void quad(const DeviceQuad& quad) {
        const bool tile = quad.texture == 0 && quad.blend != 0 && quad.weighted != 0;
        const auto mix = quad.blend == 0      ? Mix::cover
                         : tile               ? Mix::faded_tile
                         : quad.weighted != 0 ? Mix::weighted
                                              : Mix::half;
        std::optional<int32_t> pair_left;
        if (tile) {
            const auto left =
                std::max(from_.frame.clip_left(), static_cast<int32_t>(quad.vertices[0].x));
            const auto right =
                std::min(from_.frame.clip_right(), static_cast<int32_t>(quad.vertices[2].x));
            if ((right - left) % 2 == 0)
                pair_left = left;
        }
        BlendMap::Pixel under{};
        under.mesh = quad.mesh != 0;
        note(mix, under, pair_left, [&](Replay& device) { device.quad(quad); });
    }

  private:

    static constexpr uint16_t dark_clear = 0;
    static constexpr uint16_t light_clear = 0x7fff;

    static surface::Frame cleared(const surface::Frame& like) {
        surface::Frame frame(like.width(), like.height());
        frame.set_clip(like.clip_left(), like.clip_top(), like.clip_right(), like.clip_bottom());
        return frame;
    }

    template <class Draw>
    void paint(surface::Frame& frame, uint16_t clear, Draw& draw) {
        std::fill_n(frame.pixels(), frame.pixel_count(), clear);
        KingdomsSoftwareBackend record = from_.record;
        core::ImageBuffers buffers{};
        core::TextureCounts counts{};
        core::SoftwareBackend backend{record, frame, buffers, counts, from_.hooks};
        backend.fast_fill = from_.fast_fill;
        Replay device{backend, pictures_, true};
        draw(device);
    }

    BlendMap& map_;
    const core::SoftwareBackend& from_;
    const DevicePictures& pictures_;
    surface::Frame dark_;
    surface::Frame light_;
};

} // namespace

void replay_quads(
    std::span<const DeviceQuad> quads,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    BlendMap* map
) {
    const StateHold hold(backend.record);
    const Replay device{backend, pictures};
    std::optional<Tracer> tracer;
    if (map != nullptr)
        tracer.emplace(*map, backend, pictures);
    for (const auto& quad : quads) {
        if (tracer)
            tracer->quad(quad);
        device.quad(quad);
    }
}

void replay_draws(
    const KingdomsFrame& frame,
    std::size_t first,
    std::size_t last,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    BlendMap* map,
    const PackDraws* pack
) {
    const StateHold hold(backend.record);
    Replay device{backend, pictures};
    std::optional<Tracer> tracer;
    if (map != nullptr)
        tracer.emplace(*map, backend, pictures);
    for (std::size_t i = first; i < last; ++i) {
        const auto& draw = frame.draws[i];
        switch (draw.kind) {
        case DrawKind::commit:
            if (tracer)
                tracer->quad(frame.layers[draw.index]);
            device.quad(frame.layers[draw.index]);
            break;
        case DrawKind::sprite:
        case DrawKind::blended_sprite:
            if (std::ranges::binary_search(frame.shimmers, draw.index))
                break;
            if (tracer) {
                const auto& sprite = frame.sprites[draw.index];
                const auto mix = sprite.opacity                          ? Mix::weighted
                                 : draw.kind == DrawKind::blended_sprite ? Mix::half
                                                                         : Mix::cover;
                tracer->note(mix, {}, {}, [&](Replay& scratch) { scratch.sprite(sprite, false); });
            }
            device.sprite(frame.sprites[draw.index], draw.kind == DrawKind::blended_sprite);
            break;
        case DrawKind::line:
        case DrawKind::selection_line:
            if (tracer) {
                BlendMap::Pixel under{};
                under.line = true;
                tracer->note(Mix::cover, under, {}, [&](const Replay& scratch) {
                    scratch.line(frame.lines[draw.index]);
                });
            }
            device.line(frame.lines[draw.index]);
            break;
        case DrawKind::pixel_square: {
            const auto& point = frame.squares[draw.index];
            device.point(point);
            // An opaque point replaces all earlier blends at its one pixel.
            const auto& clip = backend.frame;
            if (map && point.marked && point.left >= clip.clip_left() &&
                point.left < clip.clip_right() && point.top >= clip.clip_top() &&
                point.top < clip.clip_bottom()) {
                const auto row =
                    static_cast<std::size_t>(point.top) * static_cast<std::size_t>(map->width);
                map->pixels[row + static_cast<std::size_t>(point.left)] = {};
            }
            break;
        }
        case DrawKind::model:
        case DrawKind::model_shadow: {
            // The device draws a model's rectangles instead, but a pack's
            // model has none.
            const auto& mesh = frame.meshes[draw.index];
            if (pack == nullptr || mesh.model == nullptr || !mesh.model->from_pack)
                break;
            const bool body = draw.kind == DrawKind::model;
            const auto paint = core::require_hook(
                body ? pack->body : pack->shadow,
                body ? "pack model body" : "pack model shadow",
                core::not_implemented
            );
            if (tracer) {
                const auto& fade = body ? mesh.opacity : mesh.shadow.opacity;
                const auto mix = fade                        ? Mix::weighted
                                 : !body || mesh.translucent ? Mix::half
                                                             : Mix::cover;
                BlendMap::Pixel under{};
                under.mesh = true;
                tracer->note(mix, under, {}, [&](const Replay& scratch) {
                    paint(pack->context, frame, draw.index, scratch.backend, true);
                });
            }
            paint(pack->context, frame, draw.index, backend, false);
            break;
        }
        case DrawKind::ring:
            if (tracer)
                tracer->lines([&](const Replay& scratch) {
                    scratch.ring(frame.path_points, frame.rings[draw.index]);
                });
            device.ring(frame.path_points, frame.rings[draw.index]);
            break;
        case DrawKind::bolt:
            if (tracer)
                tracer->lines([&](const Replay& scratch) {
                    scratch.bolt(frame.path_points, frame.bolts[draw.index]);
                });
            device.bolt(frame.path_points, frame.bolts[draw.index]);
            break;
        default:
            // A shot: the device draws its rectangles instead.
            break;
        }
    }
}

void replay_pending(
    const KingdomsFrame& frame,
    ReplayMark& mark,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    const PackDraws* pack,
    BlendMap* map
) {
    const auto rest = [&](const std::vector<DeviceQuad>& list, std::size_t& drawn) {
        replay_quads(std::span(list).subspan(drawn), backend, pictures, map);
        drawn = list.size();
    };
    const auto until = [&](std::size_t end) {
        if (mark.draws < end) {
            replay_draws(frame, mark.draws, end, backend, pictures, map, pack);
            mark.draws = end;
        }
    };
    rest(frame.ground, mark.ground);
    until(std::min(frame.fog_start, frame.draws.size()));
    rest(frame.shroud, mark.shroud);
    until(frame.draws.size());
}

} // namespace oa::kingdoms::present::scene
