// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/frame.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/present/drawing/rle.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

namespace oa::kingdoms::present::scene {
namespace {

using oa::present::scene::DrawKind;
using oa::present::scene::MeshDraw;
using oa::present::scene::ProjectileDraw;
using oa::present::scene::SpriteDraw;

/// Marks the numbers of pictures of a frame's own, which no address has and
/// no picture the card scene makes.
constexpr uint64_t picture_number_mark = uint64_t{1} << 62;

/// Counts a world coordinate from the camera, with 32-bit wrap.
int32_t from_camera(int32_t world, int32_t camera) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(world) - (static_cast<uint32_t>(camera) << 16)
    );
}

/// Copies a layer's picture at the size the frame shows it.
oa::formats::gaf::RenderedFrame full_size(const LayerPicture& layer) {
    oa::formats::gaf::RenderedFrame full;
    full.width = static_cast<uint16_t>(layer.width * layer.scale);
    full.height = static_cast<uint16_t>(layer.height * layer.scale);
    full.origin_x = static_cast<int16_t>(layer.origin_x * layer.scale);
    full.origin_y = static_cast<int16_t>(layer.origin_y * layer.scale);
    full.transparency_index = layer.key;
    full.pixels.reserve(std::size_t{full.width} * full.height);
    for (int32_t y = 0; y < full.height; ++y) {
        const auto row = layer.pixels.subspan(
            static_cast<std::size_t>(y / layer.scale) * static_cast<std::size_t>(layer.pitch),
            static_cast<std::size_t>(layer.width)
        );
        for (int32_t x = 0; x < full.width; ++x)
            full.pixels.push_back(row[static_cast<std::size_t>(x / layer.scale)]);
    }
    full.coverage.reserve(full.pixels.size());
    for (const uint8_t index : full.pixels)
        full.coverage.push_back(index != layer.key);
    return full;
}

/// Numbers a picture by what it shows, for it is made anew each frame.
uint64_t picture_number(const oa::formats::gaf::RenderedFrame& picture) noexcept {
    constexpr uint64_t basis = 0xcbf29ce484222325;
    constexpr uint64_t prime = 0x100000001b3;
    uint64_t number = basis;
    const auto fold = [&](uint64_t word) { number = (number ^ word) * prime; };
    fold(picture.width);
    fold(picture.height);
    fold(static_cast<uint16_t>(picture.origin_x));
    fold(static_cast<uint16_t>(picture.origin_y));
    for (const uint8_t index : picture.pixels)
        fold(index);
    return picture_number_mark | (number & (picture_number_mark - 1));
}

} // namespace

uint32_t record_shadow(
    KingdomsFrame& frame,
    const LayerPicture& picture,
    int32_t ground,
    std::optional<uint8_t> opacity
) {
    const auto place = static_cast<uint32_t>(frame.meshes.size());
    auto full = full_size(picture);
    core::Picture source{};
    source.width = full.width;
    source.height = full.height;
    source.key = full.transparency_index;
    source.data = 1;
    core::PictureAccess access{};
    access.context = full.pixels.data();
    access.resolve = [](void* pixels, oa_ref32) { return static_cast<uint8_t*>(pixels); };
    oa::present::drawing::RleEncoder encoder{};
    auto& rows = frame.shadow_rows.emplace_back();
    const auto size = core::render_write_gaf_row_lengths(encoder, nullptr, source, access);
    rows.resize(static_cast<std::size_t>(size));
    std::ignore = core::render_write_gaf_row_lengths(encoder, rows.data(), source, access);
    auto& shadow = frame.meshes.emplace_back().shadow;
    shadow.shape = oa::present::scene::ShadowShape::leaning;
    shadow.ground = ground;
    shadow.picture = {rows, full.width, full.height, full.origin_x, full.origin_y};
    shadow.opacity = opacity;
    shadow.placed = true;
    frame.draws.push_back({DrawKind::model_shadow, place});
    return place;
}

void record_shimmer(
    KingdomsFrame& frame,
    const LayerPicture& picture,
    core::PicturePoint at,
    const KingdomsPoint& unit,
    uint8_t opacity,
    uint8_t colour_set,
    std::optional<uint32_t> wearer
) {
    const auto& full = frame.pictures.emplace_back(full_size(picture));
    SpriteDraw draw{};
    draw.frame = &full;
    draw.use = oa::present::PictureUse::unit;
    draw.colour_set = colour_set;
    draw.key = picture_number(full);
    draw.place = {at.x, at.y};
    draw.world_position = oa::present::scene::FixedPoint{unit.x, unit.y, unit.z};
    // Until the body shows, this glow is the entire building. Its entrance
    // stands on the ground and disappears into the same fog.
    draw.grounded = true;
    draw.opacity = opacity;
    draw.worn = wearer.has_value();
    if (wearer)
        frame.meshes[*wearer].glow = oa::present::scene::MeshGlow{
            &frame.glow_pattern, {full.origin_x, full.origin_y}, colour_set, opacity
        };
    const auto place = static_cast<uint32_t>(frame.sprites.size());
    frame.shimmers.push_back(place);
    frame.draws.push_back({DrawKind::sprite, place});
    frame.sprites.push_back(draw);
}

void record_light(
    KingdomsFrame& frame, std::size_t first, core::PicturePoint at, int32_t elevation
) {
    using base::game_math::truncate_low32;
    constexpr int alpha_shift = 24;
    const auto& clip = frame.view.clip;
    std::vector<blit::Draw> parts;
    oa::present::scene::FrameArea bounds{clip.right, clip.bottom, clip.left, clip.top};
    for (const DeviceQuad& quad : std::span(frame.layers).subspan(first)) {
        const auto& corners = quad.vertices;
        const auto weight = [&](std::size_t corner) {
            return static_cast<uint8_t>(corners[corner].colour >> alpha_shift);
        };
        // The device weighs what is left of a rectangle it cuts off at the
        // clip from corner to corner, as if it had been given so.
        blit::Draw part{};
        part.dest_x = std::max(truncate_low32(corners[0].x), clip.left);
        part.dest_y = std::max(truncate_low32(corners[0].y), clip.top);
        part.dest_right = std::min(truncate_low32(corners[2].x), clip.right);
        part.dest_bottom = std::min(truncate_low32(corners[2].y), clip.bottom);
        part.shade = {weight(0), weight(1), weight(2), weight(3)};
        if (part.dest_x >= part.dest_right || part.dest_y >= part.dest_bottom)
            continue;
        bounds.left = std::min(bounds.left, part.dest_x);
        bounds.top = std::min(bounds.top, part.dest_y);
        bounds.right = std::max(bounds.right, part.dest_right);
        bounds.bottom = std::max(bounds.bottom, part.dest_bottom);
        parts.push_back(part);
    }
    if (parts.empty())
        return;
    static_assert(blit::weight_shares == oa::present::scene::flash_white_shares);
    oa::formats::gaf::RenderedFrame light;
    light.width = static_cast<uint16_t>(bounds.right - bounds.left);
    light.height = static_cast<uint16_t>(bounds.bottom - bounds.top);
    light.origin_x = static_cast<int16_t>(at.x - bounds.left);
    light.origin_y = static_cast<int16_t>(at.y - bounds.top);
    light.pixels.resize(std::size_t{light.width} * light.height);
    light.coverage.resize(light.pixels.size());
    std::vector<uint8_t> shares(light.width);
    for (const blit::Draw& part : parts)
        for (int32_t row = part.dest_y; row < part.dest_bottom; ++row) {
            blit::weigh_row(part, row, shares);
            const auto start = static_cast<std::size_t>(row - bounds.top) * light.width +
                               static_cast<std::size_t>(part.dest_x - bounds.left);
            const auto across = static_cast<std::size_t>(part.dest_right - part.dest_x);
            for (std::size_t column = 0; column < across; ++column) {
                if (shares[column] == 0)
                    continue;
                light.pixels[start + column] =
                    static_cast<uint8_t>(oa::present::drawing::shade_ramp_base + shares[column]);
                light.coverage[start + column] = 1;
            }
        }
    const auto& picture = frame.pictures.emplace_back(std::move(light));
    const auto fixed = [](int32_t pixels) {
        return static_cast<int32_t>(static_cast<uint32_t>(pixels) << 16);
    };
    SpriteDraw draw{};
    draw.frame = &picture;
    draw.use = oa::present::PictureUse::effect;
    draw.key = picture_number(picture);
    draw.place = {at.x, at.y};
    draw.world_position = oa::present::scene::FixedPoint{
        fixed(at.x + frame.view.camera_x),
        fixed(elevation),
        fixed(at.y + frame.view.camera_y + (elevation >> 1))
    };
    frame.flash_strength = oa::present::scene::FlashStrength::white;
    frame.draws.push_back({DrawKind::lit_sprite, static_cast<uint32_t>(frame.sprites.size())});
    frame.sprites.push_back(draw);
}

uint32_t record_mesh(
    KingdomsFrame& frame,
    const MeshRequest& request,
    std::size_t first_piece,
    std::optional<uint32_t> reserved
) {
    const auto place = reserved.value_or(static_cast<uint32_t>(frame.meshes.size()));
    if (!reserved)
        frame.meshes.emplace_back();
    using namespace oa::present::scene;
    constexpr uint8_t shown_and_cached = piece_visible | piece_cached;
    for (auto& piece : std::span(frame.mesh_pieces).subspan(first_piece)) {
        // The glow is the shape of the cached pieces, which a unit less than
        // half built does not show yet.
        if (request.glows && (piece.flags & shown_and_cached) == shown_and_cached)
            piece.flags |= piece_glows;
        if (!((piece.flags & piece_cached) != 0 ? request.shows_cached : request.shows_moving))
            piece.flags &= static_cast<uint8_t>(~piece_visible);
    }
    MeshDraw& mesh = frame.meshes[place];
    mesh.id = request.id;
    mesh.type = request.type;
    mesh.owner = request.owner;
    mesh.team = request.team;
    mesh.colour_set = request.colour_set;
    mesh.model = request.model;
    mesh.pose = request.pose;
    // The match poses a model of the game's again without saying whether it moved.
    mesh.pose_revision = request.pose_revision.value_or(frame.revision);
    mesh.first_piece = static_cast<uint32_t>(first_piece);
    mesh.piece_count = static_cast<uint32_t>(frame.mesh_pieces.size() - first_piece);
    mesh.position = {request.position.x, request.position.y, request.position.z};
    mesh.turn = request.turn;
    mesh.drawn = true;
    mesh.lit = request.lit;
    mesh.structure = request.structure;
    mesh.own = request.own;
    mesh.digger = (request.traits & OA_KINGDOMS_TRAIT_DIGGER) != 0;
    mesh.floats = (request.traits & OA_KINGDOMS_TRAIT_FLOATER) != 0;
    mesh.hovers = (request.traits & OA_KINGDOMS_TRAIT_CAN_HOVER) != 0;
    mesh.flies = (request.traits & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    mesh.translucent = request.translucent;
    mesh.scenery = request.scenery;
    mesh.cover = request.cover;
    mesh.piece_still = true;
    mesh.layered = true;
    mesh.opacity = request.opacity;
    mesh.condition = request.condition;
    // The index a dying unit is filled with.
    constexpr uint8_t dying = 255;
    if (request.silhouette)
        mesh.silhouette = dying;
    frame.draws.push_back({DrawKind::model, place});
    return place;
}

void record_shot(
    KingdomsFrame& frame,
    const oa::present::scene::MeshModel& model,
    const KingdomsPoint& point,
    const oa::present::scene::Turn& turn,
    uint8_t colour_set
) {
    if (!model.model || model.objects.empty())
        return;
    ProjectileDraw shot{};
    shot.body = {&model.model->objects.front(), model.objects.front(), turn};
    shot.position = {
        from_camera(point.x, frame.view.camera_x),
        point.y,
        from_camera(point.z, frame.view.camera_y)
    };
    shot.colour_set = colour_set;
    frame.draws.push_back({DrawKind::projectile, static_cast<uint32_t>(frame.projectiles.size())});
    frame.projectiles.push_back(shot);
}

} // namespace oa::kingdoms::present::scene
