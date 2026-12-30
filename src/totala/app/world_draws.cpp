// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TA's list of a frame's draws: where a point lands, the shadows' level and
// the decoded frames kept for it.
#include "world_draws.hpp"
#include "oa/base/game_math/wrap.hpp"

#include "pack_unit_state.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

namespace oa::app {

namespace model_render = oa::present::model;

oa::present::world_renderer::ScreenPoint project_world_point(
    const oa::present::world_renderer::BattlefieldViewport& viewport,
    const std::array<uint32_t, 3>& position,
    HeightLift lift
) noexcept {
    const auto map_x = static_cast<int32_t>(position[0]) >> 16;
    const auto map_z = static_cast<int32_t>(position[2]) >> 16;
    const auto height = static_cast<int32_t>(position[1]) >> 16;
    auto screen = oa::present::world_renderer::map_pixel_to_screen(viewport, {map_x, map_z});
    const auto scale = viewport.scale == 0.0F ? 1.0F : viewport.scale;
    if (lift == HeightLift::down) {
        const int32_t half = height >> 1;
        screen.y -= scale == 1.0F
                        ? half
                        : static_cast<int32_t>(
                              std::lround(static_cast<double>(half) * static_cast<double>(scale))
                          );
        return screen;
    }
    // At the whole scale the lift is half the height rounded half away from
    // zero, worked out in whole numbers.
    screen.y -= scale == 1.0F ? (height >= 0 ? (height + 1) / 2 : -((1 - height) / 2))
                              : static_cast<int32_t>(std::lround(
                                    static_cast<double>(height) * 0.5 * static_cast<double>(scale)
                                ));
    return screen;
}

oa::present::world_renderer::ScreenPoint place_world_point(
    const oa::present::world_renderer::BattlefieldViewport& viewport,
    const std::array<uint32_t, 3>& position,
    HeightLift lift
) noexcept {
    auto unscaled = viewport;
    unscaled.scale = 1.0F;
    return project_world_point(unscaled, position, lift);
}

bool shows_off_map(
    const WorldDrawList& list, const std::array<uint32_t, 3>& position, bool turned
) noexcept {
    using oa::base::game_math::signed_high_word;
    const int32_t x = signed_high_word(position[0]);
    const int32_t lift = turned ? 0 : signed_high_word(position[1]) >> 1;
    const int32_t y = signed_high_word(position[2]) - lift;
    return x < 0 || y < 0 || x >= list.shown_map_width || y >= list.shown_map_height;
}

bool projectile_lens_on_battlefield(
    const oa::sim::effect_particles::ExplosionView& view, const std::array<uint32_t, 3>& position
) noexcept {
    // The whole map pixels of a 16.16 value, as a signed 16-bit value.
    using oa::base::game_math::signed_high_word;
    const int32_t x = signed_high_word(position[0]) - static_cast<int16_t>(view.camera_x) +
                      oa::sim::effect_particles::battlefield_screen_x;
    const int32_t y = signed_high_word(position[2]) - static_cast<int16_t>(view.camera_y) -
                      (signed_high_word(position[1]) >> 1) +
                      oa::sim::effect_particles::battlefield_screen_y;
    return x >= view.battlefield.x1 && x <= view.battlefield.x2 && y >= view.battlefield.y1 &&
           y <= view.battlefield.y2;
}

void set_frame_shadows(
    WorldDrawList& list,
    model_render::ModelRenderer& renderer,
    model_render::ShadowTable& table,
    const model_render::ModelDisplay& display,
    const oa::Sprite* projectile_shadow,
    float zoom
) {
    list.shadow_level = model_render::shadow_level(zoom);
    renderer.shadow_table = nullptr;
    if (list.shadow_level == 0) {
        renderer.graphics_flags =
            static_cast<uint16_t>(renderer.graphics_flags & ~model_render::graphics_shadows);
        return;
    }
    // The models' silhouettes are drawn in colour 0; the projectiles'
    // shadow sprite in its own colours.
    std::array<bool, 256> colours{};
    colours[0] = true;
    model_render::note_shadow_colours(projectile_shadow, colours);
    renderer.shadow_table = table.prepare(display, list.shadow_level, colours);
}

void add_fragment(
    WorldDrawList& list,
    const oa::sim::effect_particles::ShatterFragment& fragment,
    const oa::present::model::PreparedObject& object,
    uint32_t primitive,
    const oa::present::scene::FixedPoint& position,
    const oa::present::scene::Turn& spin,
    const oa::Rect32& region
) {
    static_assert(
        oa::present::scene::fragment_points == oa::sim::effect_particles::fragment_point_count
    );
    FragmentDraw drawn{};
    for (std::size_t at = 0; at < drawn.points.size(); ++at)
        drawn.points[at] = scene_position(fragment.points[at]);
    drawn.face = object.faces[primitive];
    drawn.face.flags = fragment.look.flags;
    drawn.face.color = static_cast<uint8_t>(fragment.look.color);
    drawn.spin = spin;
    drawn.position = position;
    drawn.team = fragment.look.team_color;
    list.fragments.push_back(drawn);
    list.fragment_rasters.push_back({region, &fragment, &object.primitives[primitive]});
}

void describe_meshes(WorldDrawList& list, const oa::present::model::ModelRenderer& renderer) {
    list.view.sea_level = renderer.world->game.sea_level;
    list.mesh_pieces.clear();
    list.meshes.resize(list.models.size());
    for (std::size_t at = 0; at < list.models.size(); ++at) {
        const ModelDraw& drawn = list.models[at];
        oa::present::model::ModelRef model = drawn.model;
        const bool scenery = drawn.stand_in >= 0;
        if (scenery && static_cast<std::size_t>(drawn.stand_in) < list.stand_ins.size())
            model.unit = &list.stand_ins[static_cast<std::size_t>(drawn.stand_in)];
        MeshDraw& mesh = list.meshes[at];
        oa::present::model::describe_mesh(
            renderer,
            model,
            drawn.plan.linked,
            drawn.plan.model,
            mesh,
            list.mesh_pieces,
            drawn.root_prefix.has_value()
        );
        // A turned view draws each model where the frame's plan found it, its
        // records having moved on since.
        if (drawn.shown_position)
            mesh.position = scene_position(*drawn.shown_position);
        for (std::size_t piece = 0; piece < drawn.shown_vertices.size() && piece < mesh.piece_count;
             ++piece)
            list.mesh_pieces[mesh.first_piece + piece].points = drawn.shown_vertices[piece];
        mesh.on_map = drawn.on_map;
        mesh.scenery = scenery;
        mesh.plain = model.unit != nullptr && drawn_by_pack_shader(*model.unit);
    }
}

void clear_world_draws(WorldDrawList& list) {
    list.draws.clear();
    list.ground_pass_start = 0;
    list.squares.clear();
    list.spatial_particles.clear();
    list.sprites.clear();
    list.lines.clear();
    list.line_rasters.clear();
    list.models.clear();
    list.meshes.clear();
    list.mesh_pieces.clear();
    list.unit_markers.clear();
    list.stand_ins.clear();
    list.projectiles.clear();
    list.projectile_rasters.clear();
    list.debris.clear();
    list.debris_rasters.clear();
    list.fragments.clear();
    list.fragment_rasters.clear();
    list.lenses.clear();
    list.path_points.clear();
    list.rings.clear();
    list.bolts.clear();
    list.beams.clear();
    list.decoded_of.clear();
    list.held.clear();
    // No draw points at a kept frame between one frame's draws and the
    // next, so they can all go here.
    if (list.kept_decoded_bytes > decoded_frames_kept_bytes) {
        list.kept_decoded.clear();
        list.kept_decoded_bytes = 0;
    }
}

const oa::formats::gaf::RenderedFrame*
decoded_frame(WorldDrawList& list, const oa::formats::gaf::Frame& frame) {
    if (const auto found = list.decoded_of.find(&frame); found != list.decoded_of.end())
        return found->second;
    auto kept = list.kept_decoded.find(&frame);
    if (kept == list.kept_decoded.end()) {
        auto rendered = oa::formats::gaf::render_normal(frame);
        std::optional<oa::formats::gaf::RenderedFrame> decoded;
        if (rendered.ok()) {
            decoded = std::move(*rendered.frame);
            list.kept_decoded_bytes += decoded->pixels.size() + decoded->coverage.size();
        }
        kept = list.kept_decoded.emplace(&frame, std::move(decoded)).first;
    }
    const oa::formats::gaf::RenderedFrame* decoded =
        kept->second.has_value() ? &*kept->second : nullptr;
    list.decoded_of.emplace(&frame, decoded);
    return decoded;
}

bool draws_frame_by_frame(const oa::formats::gaf::Archive& checked, uint64_t threshold) noexcept {
    return oa::formats::gaf::decoded_bytes(checked) > threshold;
}

GafFrameCache::GafFrameCache(std::size_t budget) noexcept : budget_bytes_(budget) {
}

std::shared_ptr<const oa::formats::gaf::RenderedFrame>
GafFrameCache::find(const oa::formats::gaf::Frame* frame) {
    const auto found = entries_.find(frame);
    if (found == entries_.end())
        return nullptr;
    recent_.splice(recent_.begin(), recent_, found->second);
    return found->second->rendered;
}

bool GafFrameCache::keep(
    const oa::formats::gaf::Frame* frame,
    std::shared_ptr<const oa::formats::gaf::RenderedFrame> rendered
) {
    if (const auto found = entries_.find(frame); found != entries_.end()) {
        kept_bytes_ -= found->second->bytes;
        recent_.erase(found->second);
        entries_.erase(found);
    }
    if (rendered == nullptr)
        return false;
    const std::size_t bytes = rendered->pixels.size() + rendered->coverage.size();
    if (bytes > budget_bytes_)
        return false;
    // The kept bytes never pass the budget, so the room left cannot wrap.
    while (bytes > budget_bytes_ - kept_bytes_ && !recent_.empty()) {
        kept_bytes_ -= recent_.back().bytes;
        entries_.erase(recent_.back().frame);
        recent_.pop_back();
    }
    recent_.push_front({frame, std::move(rendered), bytes});
    entries_[frame] = recent_.begin();
    kept_bytes_ += bytes;
    return true;
}

void GafFrameCache::mark_failed(const oa::formats::gaf::Frame* frame) {
    failed_.insert(frame);
}

bool GafFrameCache::failed(const oa::formats::gaf::Frame* frame) const {
    return failed_.count(frame) != 0;
}

void GafFrameCache::clear() noexcept {
    recent_.clear();
    entries_.clear();
    failed_.clear();
    kept_bytes_ = 0;
}

const oa::formats::gaf::RenderedFrame* ranged_frame(
    WorldDrawList& list,
    GafFrameCache& cache,
    const oa::formats::gaf::Frame& frame,
    const oa::formats::gaf::ReadHooks& reader,
    std::optional<oa::formats::gaf::Error>* failure
) {
    if (const auto found = list.decoded_of.find(&frame); found != list.decoded_of.end())
        return found->second;
    if (cache.failed(&frame)) {
        list.decoded_of.emplace(&frame, nullptr);
        return nullptr;
    }
    auto rendered = cache.find(&frame);
    if (rendered == nullptr) {
        auto result = oa::formats::gaf::render_ranged(frame, reader);
        if (!result.ok()) {
            cache.mark_failed(&frame);
            if (failure != nullptr)
                *failure = std::move(result.error);
            list.decoded_of.emplace(&frame, nullptr);
            return nullptr;
        }
        rendered =
            std::make_shared<const oa::formats::gaf::RenderedFrame>(std::move(*result.frame));
        (void)cache.keep(&frame, rendered);
    }
    list.held.push_back(rendered);
    list.decoded_of.emplace(&frame, rendered.get());
    return rendered.get();
}

uint64_t sprite_key(const oa::formats::gaf::Frame& frame) noexcept {
    constexpr uint64_t decoded_bit = uint64_t{1} << 63;
    return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&frame)) | decoded_bit;
}

uint64_t sprite_key(const oa::formats::gaf::RenderedFrame& frame) noexcept {
    return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&frame));
}

void add_world_draw(WorldDrawList& list, WorldDrawKind kind, std::size_t index) {
    list.draws.push_back({kind, static_cast<uint32_t>(index)});
}

void add_world_line(WorldDrawList& list, const LineDraw& line) {
    list.lines.push_back(line);
    list.line_rasters.push_back({});
    add_world_draw(list, WorldDrawKind::line, list.lines.size() - 1);
}

void add_selection_line(WorldDrawList& list, const LineDraw& line, uint8_t palette_index) {
    list.lines.push_back(line);
    list.line_rasters.push_back({true, palette_index});
    add_world_draw(list, WorldDrawKind::selection_line, list.lines.size() - 1);
}

} // namespace oa::app
