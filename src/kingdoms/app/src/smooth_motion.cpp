// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Pictures between two ticks. The walk records the current tick. When Smooth
// motion is on, the recorded frame is then placed part of the way from the
// tick before. The match itself is left as the step wrote it.

#include "match_display.hpp"

#include "match_setup.hpp"

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/base/game_loop.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/present/scene/between_ticks.hpp"
#include "oa/present/scene/frame.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

using oa::base::game_math::rotate_xz;
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;
using oa::base::geometry::whole_view_row;
using oa::present::scene::FixedPlace;
using oa::present::scene::FixedPoint;
using oa::present::scene::MeshDraw;
using oa::present::scene::MeshPiece;
using oa::present::scene::ProjectileDraw;
using oa::present::scene::batch_ticks;
using oa::present::scene::blend_angle;
using oa::present::scene::blend_fixed;
using oa::present::scene::blend_piece_turn;
using oa::present::scene::blend_point;
using oa::present::scene::place_jumped;
using oa::present::scene::tick_fraction;
using oa::present::scene::whole_tick;
using present::scene::DeviceQuad;

static_assert(whole_tick == 0x10000);

/// The map pixels whose 16.16 corner still fits in a signed word.
constexpr int32_t corner_pixel_limit = 32768;
/// A ring or a mark this close to a unit, in map pixels, is that unit's.
constexpr int32_t attached_pixels = 64;
/// A label this close to a unit's screen place, in frame pixels, names it.
constexpr int32_t label_pixels = 24;
/// Carrier chains stop here, so a cycle cannot recurse without end.
constexpr int carrier_depth = 4;

/// The place a mesh shows: the current one, or part of the way from the last.
struct ShownBody {
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
};

/// Tells whether this picture shows the way from the tick before.
bool gliding(const MatchSoftware& software) noexcept {
    return software.smooth && software.between < whole_tick && software.places_held;
}

/// Returns the 16.16 map pixel under a corner, for a pixel that fits.
int32_t camera_fixed(int32_t pixel) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(pixel) << 16);
}

/// Returns a corner as one 16.16 word, or nothing when it does not fit.
std::optional<int32_t> corner_fixed(int32_t pixel, uint32_t phase) noexcept {
    if (pixel < -corner_pixel_limit || pixel >= corner_pixel_limit || phase > 0xFFFF)
        return std::nullopt;
    return wrap_add(camera_fixed(pixel), static_cast<int32_t>(phase));
}

/// Splits a 16.16 corner into its map pixel and the phase inside it.
void split_corner(int32_t fixed, int32_t& pixel, uint32_t& phase) noexcept {
    pixel = fixed >> 16;
    phase = static_cast<uint32_t>(fixed) & 0xFFFF;
}

/// Returns the wrapped difference as a non-negative 64-bit gap.
int64_t axis_gap(int32_t from, int32_t to) noexcept {
    const int64_t step = wrap_sub(to, from);
    return step < 0 ? -step : step;
}

/// Returns the larger of two gaps.
int64_t wider(int64_t left, int64_t right) noexcept {
    return left > right ? left : right;
}

/// Adds two angle words.
int16_t turn_add(int16_t base, int16_t delta) noexcept {
    return static_cast<int16_t>(
        static_cast<uint16_t>(static_cast<uint16_t>(base) + static_cast<uint16_t>(delta))
    );
}

/// Subtracts two angle words.
int16_t turn_sub(int16_t current, int16_t previous) noexcept {
    return static_cast<int16_t>(
        static_cast<uint16_t>(static_cast<uint16_t>(current) - static_cast<uint16_t>(previous))
    );
}

/// Returns how many map pixels `to` lies past `from`, toward negative infinity.
int32_t pixel_step(int32_t from, int32_t to) noexcept {
    return wrap_sub(to, from) >> 16;
}

/// Returns the slot copied for an index, or null when that slot was not drawn.
const SmoothPlace* held_at(const std::vector<SmoothPlace>& places, uint32_t slot) noexcept {
    if (slot >= places.size() || !places[slot].held)
        return nullptr;
    return &places[slot];
}

/// Returns the slot a carrier reference names, or -1 when it is not in the picture.
int32_t carrier_slot(const MatchSoftware& software, uint32_t carrier, uint32_t self) noexcept {
    const uint32_t base = software.unit_base;
    if (base == 0 || carrier < base)
        return -1;
    const auto stride = static_cast<uint32_t>(sizeof(KingdomsUnit));
    const uint32_t offset = carrier - base;
    if (stride == 0 || offset % stride != 0)
        return -1;
    const uint32_t slot = offset / stride;
    if (slot == self || held_at(software.places_now, slot) == nullptr)
        return -1;
    return static_cast<int32_t>(slot);
}

/// Claims the nearest unused earlier sample that `same` accepts.
template <class Sample, class Same, class Gap>
std::optional<std::size_t> claim_nearest(
    const Sample& current,
    const std::vector<Sample>& earlier,
    std::vector<char>& used,
    Same same,
    Gap gap
) {
    std::optional<std::size_t> found;
    int64_t best = 0;
    for (std::size_t index = 0; index < earlier.size(); ++index) {
        if (used[index] != 0 || !same(earlier[index], current))
            continue;
        const int64_t distance = gap(earlier[index], current);
        if (!found || distance < best) {
            found = index;
            best = distance;
        }
    }
    if (found)
        used[*found] = 1;
    return found;
}

/// Copies one mesh's posed vertices, so a later picture can start from them again.
void copy_points(const MatchSoftware& software, const MeshDraw& mesh, SmoothPlace& place) {
    const auto& pieces = software.world.mesh_pieces;
    if (mesh.piece_count == 0 || mesh.first_piece > pieces.size() ||
        mesh.piece_count > pieces.size() - mesh.first_piece) {
        place.points.clear();
        return;
    }
    place.points.resize(mesh.piece_count);
    for (uint32_t index = 0; index < mesh.piece_count; ++index) {
        const MeshPiece& piece = pieces[mesh.first_piece + index];
        place.points[index].assign(piece.points.begin(), piece.points.end());
    }
}

/// Copies a carried mesh and the ones it carries, in preorder.
void copy_carried(const MeshDraw& mesh, std::vector<CarriedSpot>& out, int depth) {
    if (depth >= carrier_depth)
        return;
    for (const MeshDraw& child : mesh.carried) {
        out.push_back(
            {child.position.x,
             child.position.y,
             child.position.z,
             child.turn.xy,
             child.turn.xz,
             child.turn.yz}
        );
        copy_carried(child, out, depth + 1);
    }
}

/// Copies the units the walk recorded, one place a slot. Scenery is left out.
///
/// @param places an earlier copy no longer needed, whose memory is used again
std::vector<SmoothPlace> read_units(
    const MatchSoftware& software,
    std::span<const KingdomsUnit> slots,
    PieceReader reader,
    void* context,
    std::vector<SmoothPlace> places
) {
    places.resize(slots.size());
    for (SmoothPlace& place : places)
        place.held = false;
    for (const MeshDraw& mesh : software.world.meshes) {
        if (mesh.scenery || mesh.id >= slots.size())
            continue;
        const KingdomsUnit& unit = slots[mesh.id];
        if (static_cast<uint32_t>(unit.slot_index) != mesh.id)
            continue;
        SmoothPlace& place = places[mesh.id];
        place.held = true;
        place.id = mesh.id;
        place.born = unit.drawn_word;
        place.x = mesh.position.x;
        place.y = mesh.position.y;
        place.z = mesh.position.z;
        place.xy = mesh.turn.xy;
        place.xz = mesh.turn.xz;
        place.yz = mesh.turn.yz;
        place.carrier = unit.carrier;
        place.pieces.clear();
        place.carried.clear();
        if (reader != nullptr)
            reader(context, mesh.id, place.pieces);
        copy_points(software, mesh, place);
        copy_carried(mesh, place.carried, 0);
    }
    return places;
}

/// Copies the frame's corner.
SmoothCorner read_corner(const MatchSoftware& software) noexcept {
    const auto& view = software.world.view;
    return {view.camera_x, view.camera_y, view.phase_x, view.phase_y};
}

/// Copies each shot into world coordinates, from the corner the walk used.
std::vector<SmoothShot> read_shots(const MatchSoftware& software, const SmoothCorner& corner) {
    std::vector<SmoothShot> shots;
    shots.reserve(software.world.projectiles.size());
    for (const ProjectileDraw& shot : software.world.projectiles) {
        SmoothShot copy{};
        copy.x = wrap_add(shot.position.x, camera_fixed(corner.camera_x));
        copy.y = shot.position.y;
        copy.z = wrap_add(shot.position.z, camera_fixed(corner.camera_y));
        copy.weapon = shot.weapon;
        copy.source = shot.source;
        copy.created = shot.created;
        copy.shadow_x = shot.shadow_place.x;
        copy.shadow_y = shot.shadow_place.y;
        copy.shadow = shot.shadow;
        shots.push_back(copy);
    }
    return shots;
}

/// Copies the pictures the walk laid on the map.
std::vector<SmoothSprite> read_sprites(const MatchSoftware& software) {
    std::vector<SmoothSprite> sprites;
    sprites.reserve(software.world.sprites.size());
    for (const auto& sprite : software.world.sprites) {
        SmoothSprite copy{};
        copy.x = sprite.place.x;
        copy.y = sprite.place.y;
        copy.key = sprite.key;
        if (sprite.world_position) {
            copy.world = true;
            copy.world_x = sprite.world_position->x;
            copy.world_y = sprite.world_position->y;
            copy.world_z = sprite.world_position->z;
        }
        sprites.push_back(copy);
    }
    return sprites;
}

/// Copies the lines the walk laid, in map pixels and in the world.
std::vector<SmoothLine> read_lines(const MatchSoftware& software) {
    std::vector<SmoothLine> lines;
    lines.reserve(software.world.lines.size());
    for (const auto& line : software.world.lines) {
        SmoothLine copy{};
        copy.x0 = line.x0;
        copy.y0 = line.y0;
        copy.x1 = line.x1;
        copy.y1 = line.y1;
        if (line.world) {
            copy.world = true;
            copy.ax = line.world->at(0).x;
            copy.ay = line.world->at(0).y;
            copy.az = line.world->at(0).z;
            copy.bx = line.world->at(1).x;
            copy.by = line.world->at(1).y;
            copy.bz = line.world->at(1).z;
        }
        lines.push_back(copy);
    }
    return lines;
}

/// Copies debris in the world.
std::vector<SmoothDebris> read_debris(const MatchSoftware& software) {
    std::vector<SmoothDebris> debris;
    debris.reserve(software.world.debris.size());
    for (const auto& piece : software.world.debris) {
        SmoothDebris copy{};
        copy.x = piece.origin.x;
        copy.y = piece.origin.y;
        copy.z = piece.origin.z;
        copy.xy = piece.body.turn.xy;
        copy.xz = piece.body.turn.xz;
        copy.yz = piece.body.turn.yz;
        copy.object = piece.body.object;
        copy.team = piece.team;
        debris.push_back(copy);
    }
    return debris;
}

/// Copies a fragment into the world, from the corner the walk used.
std::vector<SmoothFragment>
read_fragments(const MatchSoftware& software, const SmoothCorner& corner) {
    std::vector<SmoothFragment> fragments;
    fragments.reserve(software.world.fragments.size());
    for (const auto& fragment : software.world.fragments) {
        SmoothFragment copy{};
        copy.x = wrap_add(fragment.position.x, camera_fixed(corner.camera_x));
        copy.y = fragment.position.y;
        copy.z = wrap_add(fragment.position.z, camera_fixed(corner.camera_y));
        copy.xy = fragment.spin.xy;
        copy.xz = fragment.spin.xz;
        copy.yz = fragment.spin.yz;
        copy.team = fragment.team;
        copy.colour_set = fragment.colour_set;
        fragments.push_back(copy);
    }
    return fragments;
}

/// Copies sparks in the world.
std::vector<SmoothParticle> read_particles(const MatchSoftware& software) {
    std::vector<SmoothParticle> particles;
    particles.reserve(software.world.spatial_particles.size());
    for (const auto& particle : software.world.spatial_particles) {
        particles.push_back({particle.position.x, particle.position.y, particle.position.z});
    }
    return particles;
}

/// Copies ring and bolt points.
std::vector<SmoothPath> read_paths(const MatchSoftware& software) {
    std::vector<SmoothPath> paths;
    paths.reserve(software.world.path_points.size());
    for (const auto& point : software.world.path_points) {
        paths.push_back(
            {point.place.x, point.place.y, point.world.x, point.world.y, point.world.z}
        );
    }
    return paths;
}

/// Copies beams.
std::vector<SmoothBeam> read_beams(const MatchSoftware& software) {
    std::vector<SmoothBeam> beams;
    beams.reserve(software.world.beams.size());
    for (const auto& beam : software.world.beams) {
        SmoothBeam copy{};
        copy.x0 = beam.from.x;
        copy.y0 = beam.from.y;
        copy.x1 = beam.to.x;
        copy.y1 = beam.to.y;
        copy.from_x = beam.world_from.x;
        copy.from_y = beam.world_from.y;
        copy.from_z = beam.world_from.z;
        copy.to_x = beam.world_to.x;
        copy.to_y = beam.world_to.y;
        copy.to_z = beam.world_to.z;
        beams.push_back(copy);
    }
    return beams;
}

/// Copies particle squares.
std::vector<SmoothSquare> read_squares(const MatchSoftware& software) {
    std::vector<SmoothSquare> squares;
    squares.reserve(software.world.squares.size());
    for (const auto& square : software.world.squares)
        squares.push_back({square.left, square.top, square.right, square.bottom});
    return squares;
}

/// Copies lens centres.
std::vector<PixelShift> read_lenses(const MatchSoftware& software) {
    std::vector<PixelShift> lenses;
    lenses.reserve(software.world.lenses.size());
    for (const auto& lens : software.world.lenses)
        lenses.push_back({lens.x, lens.y});
    return lenses;
}

/// Copies device rectangles.
std::vector<SmoothQuad> read_quads(const std::vector<DeviceQuad>& quads) {
    std::vector<SmoothQuad> copies;
    copies.reserve(quads.size());
    for (const DeviceQuad& quad : quads) {
        SmoothQuad copy{};
        copy.x0 = quad.vertices[0].x;
        copy.y0 = quad.vertices[0].y;
        copy.x1 = quad.vertices[1].x;
        copy.y1 = quad.vertices[1].y;
        copy.x2 = quad.vertices[2].x;
        copy.y2 = quad.vertices[2].y;
        copy.x3 = quad.vertices[3].x;
        copy.y3 = quad.vertices[3].y;
        copy.mesh = quad.mesh;
        copies.push_back(copy);
    }
    return copies;
}

/// Keeps the tick before when this tick is the next one, and copies this walk.
void remember(
    MatchSoftware& software,
    std::span<const KingdomsUnit> slots,
    uint32_t tick,
    PieceReader reader,
    void* context
) {
    const SmoothCorner corner = read_corner(software);
    auto units =
        read_units(software, slots, reader, context, std::exchange(software.places_spare, {}));
    auto shots = read_shots(software, corner);
    auto sprites = read_sprites(software);
    auto debris = read_debris(software);
    auto fragments = read_fragments(software, corner);
    auto particles = read_particles(software);
    const bool same = software.places_seen && tick == software.places_tick;
    if (!same) {
        const uint32_t span = software.places_seen ? batch_ticks(software.places_tick, tick) : 0;
        if (span != 0) {
            software.places_spare =
                std::exchange(software.places_before, std::exchange(software.places_now, {}));
            software.shots_before = std::move(software.shots_now);
            software.sprites_before = std::move(software.sprites_now);
            software.debris_before = std::move(software.debris_now);
            software.fragments_before = std::move(software.fragments_now);
            software.particles_before = std::move(software.particles_now);
            software.corner_before = software.corner_now;
            software.places_held = true;
            software.motion_span = span;
        } else {
            software.places_held = false;
            software.motion_span = 0;
        }
        software.places_tick = tick;
    }
    // Walked twice in one tick, the earlier copy is let go here instead.
    if (!software.places_now.empty())
        software.places_spare = std::move(software.places_now);
    software.places_now = std::move(units);
    software.shots_now = std::move(shots);
    software.sprites_now = std::move(sprites);
    software.lines_now = read_lines(software);
    software.debris_now = std::move(debris);
    software.fragments_now = std::move(fragments);
    software.particles_now = std::move(particles);
    software.paths_now = read_paths(software);
    software.beams_now = read_beams(software);
    software.squares_now = read_squares(software);
    software.lenses_now = read_lenses(software);
    software.ground_now = read_quads(software.world.ground);
    software.layers_now = read_quads(software.world.layers);
    software.shroud_now = read_quads(software.world.shroud);
    software.corner_now = corner;
    software.places_revision = software.world.revision;
    software.places_seen = true;
}

/// Returns the place a copied unit shows, with no blend.
ShownBody body_of(const SmoothPlace& place) noexcept {
    return {place.x, place.y, place.z, place.xy, place.xz, place.yz};
}

/// Tells whether a unit kept its identity and did not jump.
bool continued(const SmoothPlace* before, const SmoothPlace& now) noexcept {
    return before != nullptr && before->born == now.born && before->carrier == now.carrier &&
           !place_jumped(before->x, now.x) && !place_jumped(before->y, now.y) &&
           !place_jumped(before->z, now.z);
}

/// Returns the place part of the way between two copies of one unit.
ShownBody blended_body(const SmoothPlace& before, const SmoothPlace& now, uint32_t fraction) {
    return {
        blend_fixed(before.x, now.x, fraction),
        blend_fixed(before.y, now.y, fraction),
        blend_fixed(before.z, now.z, fraction),
        blend_angle(before.xy, now.xy, fraction),
        blend_angle(before.xz, now.xz, fraction),
        blend_angle(before.yz, now.yz, fraction),
    };
}

/// Returns the place a slot shows. A carried unit takes its carrier's shown place.
ShownBody shown_slot(const MatchSoftware& software, uint32_t slot, int depth) noexcept {
    const SmoothPlace* now = held_at(software.places_now, slot);
    if (now == nullptr)
        return {};
    if (!gliding(software) || depth >= carrier_depth)
        return body_of(*now);
    const int32_t carrier = carrier_slot(software, now->carrier, slot);
    if (carrier >= 0) {
        const auto host_slot = static_cast<uint32_t>(carrier);
        const ShownBody host = shown_slot(software, host_slot, depth + 1);
        const SmoothPlace& host_now = software.places_now[host_slot];
        return {
            wrap_add(host.x, wrap_sub(now->x, host_now.x)),
            wrap_add(host.y, wrap_sub(now->y, host_now.y)),
            wrap_add(host.z, wrap_sub(now->z, host_now.z)),
            turn_add(host.xy, turn_sub(now->xy, host_now.xy)),
            turn_add(host.xz, turn_sub(now->xz, host_now.xz)),
            turn_add(host.yz, turn_sub(now->yz, host_now.yz)),
        };
    }
    const SmoothPlace* before = held_at(software.places_before, slot);
    if (!continued(before, *now))
        return body_of(*now);
    return blended_body(*before, *now, software.between);
}

/// Writes one piece's vertices from the stored pose, turned by the script's rate.
void write_piece(
    MeshPiece& piece,
    const std::vector<FixedPoint>& stored,
    const PieceSample* before,
    const PieceSample& current,
    uint32_t ticks,
    uint32_t fraction
) {
    const bool spin = before != nullptr;
    const int32_t centre_x =
        spin ? blend_fixed(before->centre_x, current.centre_x, fraction) : current.centre_x;
    const int32_t centre_y =
        spin ? blend_fixed(before->centre_y, current.centre_y, fraction) : current.centre_y;
    const int32_t centre_z =
        spin ? blend_fixed(before->centre_z, current.centre_z, fraction) : current.centre_z;
    const int16_t dxy =
        spin ? turn_sub(
                   blend_piece_turn(before->xy, current.xy, current.speed_xy, ticks, fraction),
                   current.xy
               )
             : 0;
    const int16_t dxz =
        spin ? turn_sub(
                   blend_piece_turn(before->xz, current.xz, current.speed_xz, ticks, fraction),
                   current.xz
               )
             : 0;
    const int16_t dyz =
        spin ? turn_sub(
                   blend_piece_turn(before->yz, current.yz, current.speed_yz, ticks, fraction),
                   current.yz
               )
             : 0;
    // The span is const because the frame lends it. The points live in the
    // frame's own buffer, which this picture is allowed to place again.
    auto* points = const_cast<FixedPoint*>(piece.points.data());
    const std::size_t count = std::min(stored.size(), piece.points.size());
    for (std::size_t index = 0; index < count; ++index) {
        int32_t rx = wrap_sub(stored[index].x, current.centre_x);
        int32_t ry = wrap_sub(stored[index].y, current.centre_y);
        int32_t rz = wrap_sub(stored[index].z, current.centre_z);
        if (dxy != 0)
            rotate_xz(dxy, &rx, &ry);
        if (dyz != 0)
            rotate_xz(dyz, &ry, &rz);
        if (dxz != 0)
            rotate_xz(dxz, &rx, &rz);
        points[index].x = wrap_add(rx, centre_x);
        points[index].y = wrap_add(ry, centre_y);
        points[index].z = wrap_add(rz, centre_z);
    }
}

/// Writes a unit's pieces from the pose the walk stored.
void write_pieces(MatchSoftware& software, MeshDraw& mesh, const SmoothPlace& now) {
    auto& pieces = software.world.mesh_pieces;
    if (mesh.piece_count == 0 || mesh.first_piece > pieces.size() ||
        mesh.piece_count > pieces.size() - mesh.first_piece)
        return;
    const SmoothPlace* before = held_at(software.places_before, mesh.id);
    const bool spin = gliding(software) && continued(before, now) && !now.pieces.empty() &&
                      before->pieces.size() == now.pieces.size();
    const uint32_t count = std::min(mesh.piece_count, static_cast<uint32_t>(now.points.size()));
    for (uint32_t index = 0; index < count; ++index) {
        const bool sampled = spin && index < now.pieces.size();
        const PieceSample* earlier = sampled ? &before->pieces[index] : nullptr;
        const PieceSample current = sampled ? now.pieces[index] : PieceSample{};
        write_piece(
            pieces[mesh.first_piece + index],
            now.points[index],
            earlier,
            current,
            software.motion_span,
            software.between
        );
    }
}

/// Moves what a mesh carries by the same step as the mesh.
void write_carried(MeshDraw& mesh, const SmoothPlace& now, const ShownBody& shown, int depth) {
    if (depth >= carrier_depth)
        return;
    const int32_t dx = wrap_sub(shown.x, now.x);
    const int32_t dy = wrap_sub(shown.y, now.y);
    const int32_t dz = wrap_sub(shown.z, now.z);
    const int16_t dxy = turn_sub(shown.xy, now.xy);
    const int16_t dxz = turn_sub(shown.xz, now.xz);
    const int16_t dyz = turn_sub(shown.yz, now.yz);
    std::size_t index = 0;
    const auto visit = [&](auto& self, MeshDraw& parent, int level) -> void {
        if (level >= carrier_depth)
            return;
        for (MeshDraw& child : parent.carried) {
            if (index >= now.carried.size())
                return;
            const CarriedSpot& spot = now.carried[index++];
            child.position.x = wrap_add(spot.x, dx);
            child.position.y = wrap_add(spot.y, dy);
            child.position.z = wrap_add(spot.z, dz);
            child.turn.xy = turn_add(spot.xy, dxy);
            child.turn.xz = turn_add(spot.xz, dxz);
            child.turn.yz = turn_add(spot.yz, dyz);
            self(self, child, level + 1);
        }
    };
    visit(visit, mesh, depth);
}

/// Writes each unit's shown place. Scenery and a mesh with no copied place stay.
void write_units(MatchSoftware& software) {
    for (MeshDraw& mesh : software.world.meshes) {
        if (mesh.scenery)
            continue;
        const SmoothPlace* now = held_at(software.places_now, mesh.id);
        if (now == nullptr)
            continue;
        const ShownBody shown = shown_slot(software, mesh.id, 0);
        mesh.position.x = shown.x;
        mesh.position.y = shown.y;
        mesh.position.z = shown.z;
        mesh.turn.xy = shown.xy;
        mesh.turn.xz = shown.xz;
        mesh.turn.yz = shown.yz;
        write_pieces(software, mesh, *now);
        write_carried(mesh, *now, shown, 0);
    }
}

/// Returns the corner this picture shows.
SmoothCorner shown_corner(const MatchSoftware& software) noexcept {
    const SmoothCorner& current = software.corner_now;
    if (!gliding(software))
        return current;
    const std::optional<int32_t> from_x =
        corner_fixed(software.corner_before.camera_x, software.corner_before.phase_x);
    const std::optional<int32_t> to_x = corner_fixed(current.camera_x, current.phase_x);
    const std::optional<int32_t> from_y =
        corner_fixed(software.corner_before.camera_y, software.corner_before.phase_y);
    const std::optional<int32_t> to_y = corner_fixed(current.camera_y, current.phase_y);
    if (!from_x || !to_x || !from_y || !to_y || place_jumped(*from_x, *to_x) ||
        place_jumped(*from_y, *to_y))
        return current;
    SmoothCorner shown{};
    split_corner(blend_fixed(*from_x, *to_x, software.between), shown.camera_x, shown.phase_x);
    split_corner(blend_fixed(*from_y, *to_y, software.between), shown.camera_y, shown.phase_y);
    return shown;
}

/// Writes the corner into the recorded view. The rest of the view stays.
void write_corner(MatchSoftware& software, const SmoothCorner& corner) noexcept {
    auto& view = software.world.view;
    view.camera_x = corner.camera_x;
    view.camera_y = corner.camera_y;
    view.phase_x = corner.phase_x;
    view.phase_y = corner.phase_y;
}

/// Tells whether two shots are the same firing.
bool same_shot(const SmoothShot& earlier, const SmoothShot& current) noexcept {
    return earlier.weapon == current.weapon && earlier.source == current.source &&
           earlier.created == current.created;
}

/// Returns the furthest axis between two shots, in 16.16.
int64_t shot_gap(const SmoothShot& earlier, const SmoothShot& current) noexcept {
    return wider(
        wider(axis_gap(earlier.x, current.x), axis_gap(earlier.y, current.y)),
        axis_gap(earlier.z, current.z)
    );
}

/// Returns each shot's world place. A shot with no earlier self stays on the tick.
std::vector<SmoothShot> shown_shots(const MatchSoftware& software) {
    std::vector<SmoothShot> shown = software.shots_now;
    if (!gliding(software))
        return shown;
    std::vector<char> used(software.shots_before.size(), 0);
    const uint32_t fraction = software.between;
    for (std::size_t index = 0; index < shown.size(); ++index) {
        const auto earlier = claim_nearest(
            software.shots_now[index], software.shots_before, used, same_shot, shot_gap
        );
        if (!earlier)
            continue;
        const SmoothShot& previous = software.shots_before[*earlier];
        const SmoothShot& current = software.shots_now[index];
        if (place_jumped(previous.x, current.x) || place_jumped(previous.y, current.y) ||
            place_jumped(previous.z, current.z))
            continue;
        shown[index].x = blend_fixed(previous.x, current.x, fraction);
        shown[index].y = blend_fixed(previous.y, current.y, fraction);
        shown[index].z = blend_fixed(previous.z, current.z, fraction);
    }
    return shown;
}

/// Returns the frame pixels a camera-relative point moves when its world place
/// and the corner both move. The camera is already in both relatives.
int32_t relative_step(
    int32_t shown_world, int32_t tick_world, int32_t shown_camera, int32_t tick_camera
) noexcept {
    const int32_t shown = wrap_sub(shown_world, camera_fixed(shown_camera));
    const int32_t tick = wrap_sub(tick_world, camera_fixed(tick_camera));
    return pixel_step(tick, shown);
}

/// Writes each shot counted from the corner this picture shows.
void write_shots(
    MatchSoftware& software, const SmoothCorner& corner, const std::vector<SmoothShot>& shown
) {
    auto& shots = software.world.projectiles;
    const std::size_t count = std::min(shots.size(), shown.size());
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothShot& world = shown[index];
        const SmoothShot& tick = software.shots_now[index];
        ProjectileDraw& shot = shots[index];
        shot.position.x = wrap_sub(world.x, camera_fixed(corner.camera_x));
        shot.position.y = world.y;
        shot.position.z = wrap_sub(world.z, camera_fixed(corner.camera_y));
        shot.shadow_place.x = wrap_add(
            tick.shadow_x,
            relative_step(world.x, tick.x, corner.camera_x, software.corner_now.camera_x)
        );
        shot.shadow_place.y = wrap_add(
            tick.shadow_y,
            relative_step(world.z, tick.z, corner.camera_y, software.corner_now.camera_y)
        );
    }
}

/// Returns how far the frame's corner moved, in map pixels: the tick minus the picture.
PixelShift camera_shift(const SmoothCorner& tick, const SmoothCorner& shown) noexcept {
    return {wrap_sub(tick.camera_x, shown.camera_x), wrap_sub(tick.camera_y, shown.camera_y)};
}

/// Returns the screen step of a unit from the tick to the place it shows.
PixelShift unit_step(const SmoothPlace& tick, const ShownBody& shown) noexcept {
    return {pixel_step(tick.x, shown.x), pixel_step(tick.z, shown.z)};
}

/// Returns the world step of a unit from the tick to the place it shows.
FixedPlace unit_world(const SmoothPlace& tick, const ShownBody& shown) noexcept {
    return {wrap_sub(shown.x, tick.x), wrap_sub(shown.y, tick.y), wrap_sub(shown.z, tick.z)};
}

/// The screen step and the world step of one unit, together.
struct ShownShift {
    int32_t x{};
    int32_t y{};
    FixedPlace world{};
};

/// Returns that step for a slot the picture holds.
ShownShift shown_shift(const MatchSoftware& software, uint32_t slot) noexcept {
    const SmoothPlace& tick = software.places_now[slot];
    const ShownBody shown = shown_slot(software, slot, 0);
    const PixelShift step = unit_step(tick, shown);
    return {step.x, step.y, unit_world(tick, shown)};
}

/// Blends a place into `shown`. A jump keeps the later place and returns false.
template <class Sample>
bool blend_sample(
    Sample& shown, const Sample& previous, const Sample& current, uint32_t fraction
) noexcept {
    if (place_jumped(previous.x, current.x) || place_jumped(previous.y, current.y) ||
        place_jumped(previous.z, current.z))
        return false;
    const FixedPlace blended = blend_point(
        {previous.x, previous.y, previous.z}, {current.x, current.y, current.z}, fraction
    );
    shown.x = blended.x;
    shown.y = blended.y;
    shown.z = blended.z;
    return true;
}

/// Blends a place and the turns on it. A jump keeps the later sample.
template <class Sample>
void blend_posed(
    Sample& shown, const Sample& previous, const Sample& current, uint32_t fraction
) noexcept {
    if (!blend_sample(shown, previous, current, fraction))
        return;
    shown.xy = blend_angle(previous.xy, current.xy, fraction);
    shown.xz = blend_angle(previous.xz, current.xz, fraction);
    shown.yz = blend_angle(previous.yz, current.yz, fraction);
}

/// Returns the nearest unit within attached_pixels of a world point, in map pixels.
std::optional<uint32_t> unit_near(const MatchSoftware& software, int32_t x, int32_t z) noexcept {
    std::optional<uint32_t> found;
    int64_t best = static_cast<int64_t>(attached_pixels) + 1;
    for (uint32_t slot = 0; slot < software.places_now.size(); ++slot) {
        const SmoothPlace* now = held_at(software.places_now, slot);
        if (now == nullptr)
            continue;
        const int64_t gap = wider(axis_gap(now->x, x) >> 16, axis_gap(now->z, z) >> 16);
        if (gap <= attached_pixels && gap < best) {
            best = gap;
            found = slot;
        }
    }
    return found;
}

/// Returns the unit a line belongs to, from either end or the point between them.
std::optional<uint32_t> line_unit(const MatchSoftware& software, const SmoothLine& line) noexcept {
    if (!line.world || !gliding(software))
        return std::nullopt;
    const int32_t mid_x = wrap_add(line.ax, wrap_sub(line.bx, line.ax) / 2);
    const int32_t mid_z = wrap_add(line.az, wrap_sub(line.bz, line.az) / 2);
    std::optional<uint32_t> found = unit_near(software, line.ax, line.az);
    if (!found)
        found = unit_near(software, line.bx, line.bz);
    if (!found)
        found = unit_near(software, mid_x, mid_z);
    return found;
}

/// Writes pictures so a moving one keeps its place and a still one keeps the ground.
void write_sprites(MatchSoftware& software, const PixelShift& camera) {
    auto& sprites = software.world.sprites;
    const std::size_t count = std::min(sprites.size(), software.sprites_now.size());
    std::vector<char> label(sprites.size(), 0);
    for (uint32_t index : software.world.labels) {
        if (index < label.size())
            label[index] = 1;
    }
    std::vector<char> used(software.sprites_before.size(), 0);
    const bool glide = gliding(software);
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothSprite& current = software.sprites_now[index];
        auto& sprite = sprites[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        FixedPoint world{current.world_x, current.world_y, current.world_z};
        if (glide && current.world) {
            const auto earlier = claim_nearest(
                current,
                software.sprites_before,
                used,
                [](const SmoothSprite& before, const SmoothSprite& now) {
                    return before.key == now.key && before.world && now.world;
                },
                [](const SmoothSprite& before, const SmoothSprite& now) {
                    return wider(
                        wider(
                            axis_gap(before.world_x, now.world_x),
                            axis_gap(before.world_y, now.world_y)
                        ),
                        axis_gap(before.world_z, now.world_z)
                    );
                }
            );
            if (earlier) {
                const SmoothSprite& previous = software.sprites_before[*earlier];
                const bool jumped = place_jumped(previous.world_x, current.world_x) ||
                                    place_jumped(previous.world_y, current.world_y) ||
                                    place_jumped(previous.world_z, current.world_z);
                if (!jumped) {
                    const FixedPlace blended = blend_point(
                        {previous.world_x, previous.world_y, previous.world_z},
                        {current.world_x, current.world_y, current.world_z},
                        software.between
                    );
                    world = {blended.x, blended.y, blended.z};
                    dx = wrap_add(dx, pixel_step(current.world_x, blended.x));
                    if (label[index] != 0) {
                        const int32_t from = whole_view_row(current.world_y, current.world_z, 0);
                        const int32_t to = whole_view_row(blended.y, blended.z, 0);
                        dy = wrap_add(dy, wrap_sub(to, from));
                    } else {
                        dy = wrap_add(dy, pixel_step(current.world_z, blended.z));
                    }
                }
            }
        }
        sprite.place.x = wrap_add(current.x, dx);
        sprite.place.y = wrap_add(current.y, dy);
        if (current.world && sprite.world_position)
            sprite.world_position = world;
    }
}

/// Writes lines. One on a unit moves with that unit; every line moves with the corner.
void write_lines(MatchSoftware& software, const PixelShift& camera) {
    auto& lines = software.world.lines;
    const std::size_t count = std::min(lines.size(), software.lines_now.size());
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothLine& snap = software.lines_now[index];
        auto& line = lines[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        FixedPlace shift{};
        if (const auto slot = line_unit(software, snap)) {
            const ShownShift held = shown_shift(software, *slot);
            dx = wrap_add(dx, held.x);
            dy = wrap_add(dy, held.y);
            shift = held.world;
        }
        line.x0 = wrap_add(snap.x0, dx);
        line.y0 = wrap_add(snap.y0, dy);
        line.x1 = wrap_add(snap.x1, dx);
        line.y1 = wrap_add(snap.y1, dy);
        if (snap.world && line.world) {
            line.world->at(0) = {
                wrap_add(snap.ax, shift.x), wrap_add(snap.ay, shift.y), wrap_add(snap.az, shift.z)
            };
            line.world->at(1) = {
                wrap_add(snap.bx, shift.x), wrap_add(snap.by, shift.y), wrap_add(snap.bz, shift.z)
            };
        }
    }
}

/// Writes a ring or bolt point. One on a unit moves with that unit.
void write_paths(MatchSoftware& software, const PixelShift& camera) {
    auto& points = software.world.path_points;
    const std::size_t count = std::min(points.size(), software.paths_now.size());
    const bool glide = gliding(software);
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothPath& snap = software.paths_now[index];
        auto& point = points[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        FixedPlace shift{};
        if (glide) {
            if (const auto slot = unit_near(software, snap.world_x, snap.world_z)) {
                const ShownShift held = shown_shift(software, *slot);
                dx = wrap_add(dx, held.x);
                dy = wrap_add(dy, held.y);
                shift = held.world;
            }
        }
        point.place.x = wrap_add(snap.x, dx);
        point.place.y = wrap_add(snap.y, dy);
        point.world.x = wrap_add(snap.world_x, shift.x);
        point.world.y = wrap_add(snap.world_y, shift.y);
        point.world.z = wrap_add(snap.world_z, shift.z);
    }
}

/// Writes a beam. An end on a unit moves with that unit; the picture moves with the corner.
void write_beams(MatchSoftware& software, const PixelShift& camera) {
    auto& beams = software.world.beams;
    const std::size_t count = std::min(beams.size(), software.beams_now.size());
    const bool glide = gliding(software);
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothBeam& snap = software.beams_now[index];
        auto& beam = beams[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        FixedPlace shift{};
        if (glide) {
            auto slot = unit_near(software, snap.from_x, snap.from_z);
            if (!slot)
                slot = unit_near(software, snap.to_x, snap.to_z);
            if (slot) {
                const ShownShift held = shown_shift(software, *slot);
                dx = wrap_add(dx, held.x);
                dy = wrap_add(dy, held.y);
                shift = held.world;
            }
        }
        beam.from.x = wrap_add(snap.x0, dx);
        beam.from.y = wrap_add(snap.y0, dy);
        beam.to.x = wrap_add(snap.x1, dx);
        beam.to.y = wrap_add(snap.y1, dy);
        beam.world_from = {
            wrap_add(snap.from_x, shift.x),
            wrap_add(snap.from_y, shift.y),
            wrap_add(snap.from_z, shift.z)
        };
        beam.world_to = {
            wrap_add(snap.to_x, shift.x), wrap_add(snap.to_y, shift.y), wrap_add(snap.to_z, shift.z)
        };
    }
}

/// Tells whether two pieces of debris are the same object.
bool same_debris(const SmoothDebris& earlier, const SmoothDebris& current) noexcept {
    return earlier.object == current.object && earlier.team == current.team;
}

/// Returns the furthest axis between two pieces of debris.
int64_t debris_gap(const SmoothDebris& earlier, const SmoothDebris& current) noexcept {
    return wider(
        wider(axis_gap(earlier.x, current.x), axis_gap(earlier.y, current.y)),
        axis_gap(earlier.z, current.z)
    );
}

/// Writes debris in the world. The drawer takes the camera off, so the origin stays world.
void write_debris(MatchSoftware& software) {
    auto& debris = software.world.debris;
    const std::size_t count = std::min(debris.size(), software.debris_now.size());
    std::vector<char> used(software.debris_before.size(), 0);
    const bool glide = gliding(software);
    const uint32_t fraction = software.between;
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothDebris& current = software.debris_now[index];
        SmoothDebris shown = current;
        if (glide) {
            const auto earlier =
                claim_nearest(current, software.debris_before, used, same_debris, debris_gap);
            if (earlier)
                blend_posed(shown, software.debris_before[*earlier], current, fraction);
        }
        auto& piece = debris[index];
        piece.origin = {shown.x, shown.y, shown.z};
        piece.body.turn = {shown.xy, shown.xz, shown.yz};
    }
}

/// Tells whether two fragments are the same shatter.
bool same_fragment(const SmoothFragment& earlier, const SmoothFragment& current) noexcept {
    return earlier.team == current.team && earlier.colour_set == current.colour_set;
}

/// Returns the furthest axis between two fragments, in the world.
int64_t fragment_gap(const SmoothFragment& earlier, const SmoothFragment& current) noexcept {
    return wider(
        wider(axis_gap(earlier.x, current.x), axis_gap(earlier.y, current.y)),
        axis_gap(earlier.z, current.z)
    );
}

/// Writes fragments counted from the corner this picture shows.
void write_fragments(MatchSoftware& software, const SmoothCorner& corner) {
    auto& fragments = software.world.fragments;
    const std::size_t count = std::min(fragments.size(), software.fragments_now.size());
    std::vector<char> used(software.fragments_before.size(), 0);
    const bool glide = gliding(software);
    const uint32_t fraction = software.between;
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothFragment& current = software.fragments_now[index];
        SmoothFragment shown = current;
        if (glide) {
            const auto earlier = claim_nearest(
                current, software.fragments_before, used, same_fragment, fragment_gap
            );
            if (earlier)
                blend_posed(shown, software.fragments_before[*earlier], current, fraction);
        }
        auto& fragment = fragments[index];
        fragment.position.x = wrap_sub(shown.x, camera_fixed(corner.camera_x));
        fragment.position.y = shown.y;
        fragment.position.z = wrap_sub(shown.z, camera_fixed(corner.camera_y));
        fragment.spin = {shown.xy, shown.xz, shown.yz};
    }
}

/// Returns the furthest axis between two sparks.
int64_t particle_gap(const SmoothParticle& earlier, const SmoothParticle& current) noexcept {
    return wider(
        wider(axis_gap(earlier.x, current.x), axis_gap(earlier.y, current.y)),
        axis_gap(earlier.z, current.z)
    );
}

/// Writes sparks, and moves each spark's square with it and with the corner.
void write_particles(MatchSoftware& software, const PixelShift& camera) {
    auto& particles = software.world.spatial_particles;
    auto& squares = software.world.squares;
    const std::size_t particle_count = std::min(particles.size(), software.particles_now.size());
    std::vector<char> used(software.particles_before.size(), 0);
    const bool glide = gliding(software);
    const uint32_t fraction = software.between;
    std::vector<PixelShift> steps(particle_count);
    for (std::size_t index = 0; index < particle_count; ++index) {
        const SmoothParticle& current = software.particles_now[index];
        SmoothParticle shown = current;
        if (glide) {
            const auto earlier = claim_nearest(
                current,
                software.particles_before,
                used,
                [](const SmoothParticle&, const SmoothParticle&) { return true; },
                particle_gap
            );
            if (earlier)
                blend_sample(shown, software.particles_before[*earlier], current, fraction);
        }
        particles[index].position = {shown.x, shown.y, shown.z};
        steps[index] = {pixel_step(current.x, shown.x), pixel_step(current.z, shown.z)};
    }
    const std::size_t square_count = std::min(squares.size(), software.squares_now.size());
    for (std::size_t index = 0; index < square_count; ++index) {
        const SmoothSquare& snap = software.squares_now[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        if (index < steps.size()) {
            dx = wrap_add(dx, steps[index].x);
            dy = wrap_add(dy, steps[index].y);
        }
        auto& square = squares[index];
        square.left = wrap_add(snap.left, dx);
        square.right = wrap_add(snap.right, dx);
        square.top = wrap_add(snap.top, dy);
        square.bottom = wrap_add(snap.bottom, dy);
    }
}

/// Writes lens centres by the shot they belong to, in that shot's screen step.
void write_lenses(
    MatchSoftware& software, const SmoothCorner& corner, const std::vector<SmoothShot>& shown
) {
    auto& lenses = software.world.lenses;
    const std::size_t count = std::min(lenses.size(), software.lenses_now.size());
    const PixelShift camera = camera_shift(software.corner_now, corner);
    for (std::size_t index = 0; index < count; ++index) {
        const PixelShift& snap = software.lenses_now[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        if (index < shown.size() && index < software.shots_now.size()) {
            const SmoothShot& world = shown[index];
            const SmoothShot& tick = software.shots_now[index];
            dx = relative_step(world.x, tick.x, corner.camera_x, software.corner_now.camera_x);
            dy = relative_step(world.z, tick.z, corner.camera_y, software.corner_now.camera_y);
        }
        lenses[index].x = wrap_add(snap.x, dx);
        lenses[index].y = wrap_add(snap.y, dy);
    }
}

/// Writes device rectangles. The ground and the shroud move with the corner.
/// A rectangle tagged with a mesh moves with that mesh as well.
void write_quads(
    MatchSoftware& software,
    std::vector<DeviceQuad>& quads,
    const std::vector<SmoothQuad>& snaps,
    const PixelShift& camera
) {
    const std::size_t count = std::min(quads.size(), snaps.size());
    const bool glide = gliding(software);
    for (std::size_t index = 0; index < count; ++index) {
        const SmoothQuad& snap = snaps[index];
        int32_t dx = camera.x;
        int32_t dy = camera.y;
        if (glide && snap.mesh != 0 && snap.mesh <= software.world.meshes.size()) {
            const MeshDraw& mesh = software.world.meshes[snap.mesh - 1];
            if (!mesh.scenery) {
                if (const SmoothPlace* tick = held_at(software.places_now, mesh.id)) {
                    const ShownBody shown = shown_slot(software, mesh.id, 0);
                    const PixelShift step = unit_step(*tick, shown);
                    dx = wrap_add(dx, step.x);
                    dy = wrap_add(dy, step.y);
                }
            }
        }
        const float sx = static_cast<float>(dx);
        const float sy = static_cast<float>(dy);
        auto& quad = quads[index];
        quad.vertices[0].x = snap.x0 + sx;
        quad.vertices[0].y = snap.y0 + sy;
        quad.vertices[1].x = snap.x1 + sx;
        quad.vertices[1].y = snap.y1 + sy;
        quad.vertices[2].x = snap.x2 + sx;
        quad.vertices[2].y = snap.y2 + sy;
        quad.vertices[3].x = snap.x3 + sx;
        quad.vertices[3].y = snap.y3 + sy;
    }
}

/// Writes the frame from the copied places and this picture's fraction.
void apply(MatchSoftware& software) {
    const SmoothCorner corner = shown_corner(software);
    const PixelShift camera = camera_shift(software.corner_now, corner);
    const std::vector<SmoothShot> shots = shown_shots(software);
    write_corner(software, corner);
    write_units(software);
    write_shots(software, corner, shots);
    write_sprites(software, camera);
    write_lines(software, camera);
    write_paths(software, camera);
    write_beams(software, camera);
    write_debris(software);
    write_fragments(software, corner);
    write_particles(software, camera);
    write_lenses(software, corner, shots);
    write_quads(software, software.world.ground, software.ground_now, camera);
    write_quads(software, software.world.layers, software.layers_now, camera);
    write_quads(software, software.world.shroud, software.shroud_now, camera);
}

/// Shows the current tick whole and starts the pacer again from there.
void hold_whole(MatchSoftware& software) noexcept {
    software.between = whole_tick;
    software.motion_alpha = 1.F;
    software.motion_hold = true;
}

/// Returns the corner a label's picture shows, from the tick before to this view.
SmoothCorner label_corner(const MatchSoftware& software, int32_t view_x, int32_t view_y) noexcept {
    const SmoothCorner tick{view_x, view_y, 0, 0};
    const std::optional<int32_t> from_x =
        corner_fixed(software.corner_now.camera_x, software.corner_now.phase_x);
    const std::optional<int32_t> to_x = corner_fixed(view_x, 0);
    const std::optional<int32_t> from_y =
        corner_fixed(software.corner_now.camera_y, software.corner_now.phase_y);
    const std::optional<int32_t> to_y = corner_fixed(view_y, 0);
    if (!from_x || !to_x || !from_y || !to_y || place_jumped(*from_x, *to_x) ||
        place_jumped(*from_y, *to_y))
        return tick;
    SmoothCorner shown{};
    split_corner(blend_fixed(*from_x, *to_x, software.between), shown.camera_x, shown.phase_x);
    split_corner(blend_fixed(*from_y, *to_y, software.between), shown.camera_y, shown.phase_y);
    return shown;
}

/// Returns how far one unit's screen place moves from this tick back toward the last.
PixelShift label_unit_step(
    const MatchSoftware& software, std::span<const KingdomsUnit> slots, uint32_t slot
) noexcept {
    if (slot >= slots.size())
        return {};
    const SmoothPlace* previous = held_at(software.places_now, slot);
    const KingdomsUnit& unit = slots[slot];
    if (previous == nullptr || previous->born != unit.drawn_word ||
        place_jumped(previous->x, unit.pos_x) || place_jumped(previous->y, unit.pos_y) ||
        place_jumped(previous->z, unit.pos_z))
        return {};
    const uint32_t fraction = software.between;
    const int32_t shown_x = blend_fixed(previous->x, unit.pos_x, fraction);
    const int32_t shown_y = blend_fixed(previous->y, unit.pos_y, fraction);
    const int32_t shown_z = blend_fixed(previous->z, unit.pos_z, fraction);
    const int32_t from_row = whole_view_row(unit.pos_y, unit.pos_z, 0);
    const int32_t to_row = whole_view_row(shown_y, shown_z, 0);
    return {pixel_step(unit.pos_x, shown_x), wrap_sub(to_row, from_row)};
}

} // namespace

void show_between_ticks(
    MatchSoftware& software,
    std::span<const KingdomsUnit> slots,
    uint32_t tick,
    uint32_t unit_base,
    PieceReader reader,
    void* context
) {
    software.unit_base = unit_base;
    const bool fresh = !software.places_seen ||
                       software.world.revision != software.places_revision ||
                       tick != software.places_tick;
    if (fresh)
        remember(software, slots, tick, reader, context);
    apply(software);
}

void set_smooth_fraction(MatchSoftware& software, float fraction, bool stick) {
    software.between = tick_fraction(fraction);
    software.motion_alpha = fraction;
    software.motion_hold = false;
    software.fraction_stuck = stick;
}

void note_smooth_fraction(MatchSoftware& software, const SmoothClock& clock) {
    if (software.fraction_stuck) {
        software.fraction_stuck = false;
        return;
    }
    if (!software.smooth || clock.fixed || clock.paused) {
        hold_whole(software);
        return;
    }
    if (clock.replay) {
        set_smooth_fraction(software, clock.replay_fraction, false);
        return;
    }
    oa::base::game_loop::Timing timing{};
    timing.previous_clock = clock.last_clock;
    timing.remainder = clock.remainder;
    timing.tick = clock.tick;
    timing.actual_rate = clock.live_speed > 0 && clock.live_speed <= 65535
                             ? static_cast<uint16_t>(clock.live_speed)
                             : 0;
    oa::app::frame_pacing::FrameTicks ticks{};
    ticks.whole = false;
    ticks.owed = clock.owed;
    ticks.ran = clock.ran;
    ticks.unit_frames = software.pace_units;
    oa::app::frame_pacing::TickPresentation presentation{
        software.motion_alpha, software.motion_hold
    };
    const double seconds = match_calls::elapsed(nullptr);
    uint64_t now_ns = 0;
    if (seconds > 0.0) {
        const double nanos =
            seconds * static_cast<double>(oa::app::frame_pacing::kNanosecondsPerSecond);
        if (nanos < static_cast<double>(std::numeric_limits<uint64_t>::max()))
            now_ns = static_cast<uint64_t>(nanos);
    }
    const float alpha =
        oa::app::frame_pacing::next_presentation_alpha(presentation, timing, ticks, now_ns);
    software.motion_alpha = presentation.alpha;
    software.motion_hold = presentation.hold;
    software.between = tick_fraction(alpha);
}

int32_t fog_cells_beyond(const MatchSoftware& software, int32_t view_x, int32_t view_y) noexcept {
    if (!software.smooth || !software.places_seen)
        return 0;
    int32_t reach = 0;
    // The corner copied last belongs to the tick before, or to this tick when
    // it is walked again. A longer step is not shown part of the way.
    for (const SmoothCorner& corner : {software.corner_before, software.corner_now}) {
        const int32_t step = std::max(
            std::abs(wrap_sub(view_x, corner.camera_x)), std::abs(wrap_sub(view_y, corner.camera_y))
        );
        if (step <= oa::present::scene::unit_jump_pixels)
            reach = std::max(reach, step);
    }
    constexpr int32_t cell = oa::present::scene::fog_tile_pixels;
    return (reach + cell - 1) / cell;
}

std::array<double, 2> shown_corner_shift(const MatchSoftware& software) noexcept {
    const SmoothCorner& tick = software.corner_now;
    const SmoothCorner shown = shown_corner(software);
    constexpr double whole_pixel = 0x10000;
    const auto part = [](uint32_t phase) { return static_cast<double>(phase) / whole_pixel; };
    return {
        shown.camera_x - tick.camera_x + part(shown.phase_x) - part(tick.phase_x),
        shown.camera_y - tick.camera_y + part(shown.phase_y) - part(tick.phase_y)
    };
}

PixelShift label_shift_at(
    const MatchSoftware& software,
    std::span<const KingdomsUnit> slots,
    int32_t x,
    int32_t y,
    int32_t view_x,
    int32_t view_y
) {
    if (!software.smooth || software.between >= whole_tick || !software.places_held)
        return {};
    int found = -1;
    int32_t best = label_pixels + 1;
    const uint32_t count = static_cast<uint32_t>(
        std::min(slots.size(), static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()))
    );
    for (uint32_t slot = 0; slot < count; ++slot) {
        const KingdomsUnit& unit = slots[slot];
        if (static_cast<uint32_t>(unit.slot_index) != slot)
            continue;
        const int32_t column = wrap_sub(unit.pos_x >> 16, view_x);
        const int32_t row = whole_view_row(unit.pos_y, unit.pos_z, view_y);
        const int32_t across = column > x ? column - x : x - column;
        const int32_t down = row > y ? row - y : y - row;
        const int32_t gap = across > down ? across : down;
        if (gap <= label_pixels && gap < best) {
            best = gap;
            found = static_cast<int>(slot);
        }
    }
    if (found < 0)
        return {};
    const auto slot = static_cast<uint32_t>(found);
    const SmoothCorner shown = label_corner(software, view_x, view_y);
    const PixelShift camera{wrap_sub(view_x, shown.camera_x), wrap_sub(view_y, shown.camera_y)};
    const KingdomsUnit& unit = slots[slot];
    const int32_t carrier = carrier_slot(software, unit.carrier, slot);
    const uint32_t followed = carrier >= 0 ? static_cast<uint32_t>(carrier) : slot;
    const PixelShift body = label_unit_step(software, slots, followed);
    return {wrap_add(body.x, camera.x), wrap_add(body.y, camera.y)};
}

} // namespace oa::kingdoms::app
