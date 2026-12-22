// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/replay.hpp"

#include "device_state.hpp"

#include <algorithm>

namespace oa::kingdoms::present::scene {
namespace {

using oa::present::scene::DrawKind;
using oa::present::scene::LineDraw;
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
    bool isolate{};
    KingdomsDrawHolder holder{0, 0, 1};

    void quad(const DeviceQuad& command) const {
        auto& record = backend.record;
        record.blend_enabled = isolate ? 0 : command.blend;
        record.weighted_blend = command.weighted;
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
            draw.opacity.has_value(),
            draw.opacity.value_or(0)
        );
    }

    void line(const LineDraw& draw) const {
        backend.draw_line(draw.x0, draw.y0, draw.x1, draw.y1, pack_colour(draw.color, draw.marked));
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

} // namespace

void replay_quads(
    std::span<const DeviceQuad> quads,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    bool isolate
) {
    const StateHold hold(backend.record);
    const Replay device{backend, pictures, isolate};
    for (const auto& quad : quads)
        device.quad(quad);
}

void replay_draws(
    const KingdomsFrame& frame,
    std::size_t first,
    std::size_t last,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures,
    bool isolate
) {
    const StateHold hold(backend.record);
    Replay device{backend, pictures, isolate};
    for (std::size_t i = first; i < last; ++i) {
        const auto& draw = frame.draws[i];
        switch (draw.kind) {
        case DrawKind::commit:
            device.quad(frame.layers[draw.index]);
            break;
        case DrawKind::sprite:
        case DrawKind::blended_sprite:
            device.sprite(frame.sprites[draw.index], draw.kind == DrawKind::blended_sprite);
            break;
        case DrawKind::line:
            device.line(frame.lines[draw.index]);
            break;
        case DrawKind::pixel_square:
            device.point(frame.squares[draw.index]);
            break;
        default:
            // A model or a shot: the device draws its rectangles instead.
            break;
        }
    }
}

void replay_pending(
    const KingdomsFrame& frame,
    ReplayMark& mark,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures
) {
    const auto rest = [&](const std::vector<DeviceQuad>& list, std::size_t& drawn) {
        replay_quads(std::span(list).subspan(drawn), backend, pictures);
        drawn = list.size();
    };
    const auto until = [&](std::size_t end) {
        if (mark.draws < end) {
            replay_draws(frame, mark.draws, end, backend, pictures);
            mark.draws = end;
        }
    };
    rest(frame.ground, mark.ground);
    until(std::min(frame.fog_start, frame.draws.size()));
    rest(frame.shroud, mark.shroud);
    until(frame.draws.size());
}

} // namespace oa::kingdoms::present::scene
