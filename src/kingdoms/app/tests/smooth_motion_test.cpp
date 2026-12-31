// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Full 3D picture between two ticks. Smooth motion on, a unit, its pieces,
// a shot and the camera stand part of the way from the tick before. A jump, a
// new unit, a change of carrier that names nothing, scenery, a wide gap, the
// switch off and a whole fraction stay on the tick the walk recorded. Shots
// pair by who they are. The match's unit is not written.

#include "match_display.hpp"

#include "oa/present/model_pipeline.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace {

namespace app = oa::kingdoms::app;
namespace scene = oa::present::scene;

/// Half a tick, and the places a step of 32 map pixels has at that fraction.
constexpr uint32_t half_tick = 0x8000;
constexpr int32_t landed = 32 << 16;
constexpr int32_t halfway = 16 << 16;
constexpr int16_t quarter_turn = 0x4000;
constexpr int16_t eighth_turn = 0x2000;
/// A step of 64 map pixels still shows between its places. One more does not.
constexpr int32_t still_blended = 64 << 16;
constexpr int32_t jumped = 65 << 16;

/// One display and one unit. The unit's world place is a sentinel: drawing
/// between ticks must leave it.
struct Picture {
    app::MatchSoftware software{64, 64, {}};
    std::vector<oa::kingdoms::KingdomsUnit> slots{1};

    Picture() {
        slots[0].slot_index = 0;
        slots[0].drawn_word = 11;
        slots[0].pos_x = 99;
        software.smooth = true;
        software.between = half_tick;
    }
};

void show(Picture& picture, uint32_t tick) {
    app::show_between_ticks(picture.software, picture.slots, tick);
}

void place_unit(Picture& picture, int32_t x, int16_t heading) {
    scene::MeshDraw mesh{};
    mesh.id = 0;
    mesh.position.x = x;
    mesh.turn.xy = heading;
    picture.software.world.meshes.clear();
    picture.software.world.meshes.push_back(std::move(mesh));
}

void place_shot(Picture& picture, int32_t x, int32_t y, int32_t z) {
    scene::ProjectileDraw shot{};
    shot.position.x = x;
    shot.position.y = y;
    shot.position.z = z;
    picture.software.world.projectiles.clear();
    picture.software.world.projectiles.push_back(shot);
}

/// A carried unit on the same carrier, its shot, and a second look at the
/// same tick: the picture stays halfway, and a corrupted frame is put back.
void a_picture_between_two_ticks_stands_halfway() {
    Picture picture;
    picture.slots[0].carrier = 4;
    place_unit(picture, 0, 0);
    place_shot(picture, 0, 0, 0);
    show(picture, 1);
    place_unit(picture, landed, quarter_turn);
    place_shot(picture, landed, landed, 0);
    show(picture, 2);

    const auto& mesh = picture.software.world.meshes[0];
    OA_CHECK(mesh.position.x == halfway);
    OA_CHECK(mesh.position.y == 0);
    OA_CHECK(mesh.position.z == 0);
    OA_CHECK(mesh.turn.xy == eighth_turn);
    OA_CHECK(mesh.turn.xz == 0);
    OA_CHECK(mesh.turn.yz == 0);
    const auto& shot = picture.software.world.projectiles[0];
    OA_CHECK(shot.position.x == halfway);
    OA_CHECK(shot.position.y == halfway);
    OA_CHECK(shot.position.z == 0);
    OA_CHECK(picture.slots[0].pos_x == 99);

    picture.software.world.meshes[0].position.x = 1;
    picture.software.world.meshes[0].turn.xy = 1;
    picture.software.world.projectiles[0].position.x = 1;
    show(picture, 2);
    OA_CHECK(picture.software.world.meshes[0].position.x == halfway);
    OA_CHECK(picture.software.world.meshes[0].turn.xy == eighth_turn);
    OA_CHECK(picture.software.world.projectiles[0].position.x == halfway);
    OA_CHECK(picture.slots[0].pos_x == 99);

    const auto midway = oa::present::model_pipeline::project_fixed(halfway, 0, 0, 1, false, false);
    const auto there = oa::present::model_pipeline::project_fixed(landed, 0, 0, 1, false, false);
    OA_CHECK(midway.x != there.x);
}

/// The corner stands halfway, including a step that ends half a pixel back.
void the_camera_stands_halfway() {
    Picture picture;
    show(picture, 1);
    picture.software.world.view.camera_x = 32;
    picture.software.world.view.camera_y = -1;
    picture.software.world.view.phase_y = 0x8000;
    show(picture, 2);
    const auto& view = picture.software.world.view;
    OA_CHECK(view.camera_x == 16);
    const auto shift = app::shown_corner_shift(picture.software);
    OA_CHECK(shift[0] == view.camera_x + view.phase_x / 65536.0 - 32);
    OA_CHECK(view.phase_x == 0);
    OA_CHECK(view.camera_y == -1);
    OA_CHECK(view.phase_y == 0xC000);
}

/// The fog is walked as many cells past the view as the picture can show on the
/// way from the tick before. A view at rest, one that jumped and a picture with
/// Smooth motion off need none.
void the_fog_reaches_as_far_as_the_view_moves_back() {
    Picture picture;
    OA_CHECK(app::fog_cells_beyond(picture.software, 100, 100) == 0);
    show(picture, 1);
    OA_CHECK(app::fog_cells_beyond(picture.software, 0, 0) == 0);
    OA_CHECK(app::fog_cells_beyond(picture.software, 1, 0) == 1);
    OA_CHECK(app::fog_cells_beyond(picture.software, 0, -32) == 1);
    OA_CHECK(app::fog_cells_beyond(picture.software, 33, 2) == 2);
    OA_CHECK(app::fog_cells_beyond(picture.software, 65, 0) == 0);
    // Walked again within the tick, the view still comes from the corner before.
    picture.software.world.view.camera_x = 40;
    show(picture, 2);
    OA_CHECK(app::fog_cells_beyond(picture.software, 40, 0) == 2);
    picture.software.smooth = false;
    OA_CHECK(app::fog_cells_beyond(picture.software, 40, 0) == 0);
}

/// Sixty-four map pixels still blends. Sixty-five, or a jump on one axis of a
/// shorter step, shows the place the walk recorded.
void a_jump_shows_the_landing_place() {
    Picture blended;
    place_unit(blended, 0, 0);
    show(blended, 1);
    place_unit(blended, still_blended, 0);
    show(blended, 2);
    // Half of 64 map pixels is 32.
    OA_CHECK(blended.software.world.meshes[0].position.x == (32 << 16));

    Picture jump;
    place_unit(jump, 0, 0);
    show(jump, 1);
    place_unit(jump, jumped, 0);
    show(jump, 2);
    OA_CHECK(jump.software.world.meshes[0].position.x == jumped);

    Picture one_axis;
    place_unit(one_axis, 0, 0);
    show(one_axis, 1);
    place_unit(one_axis, landed, 0);
    one_axis.software.world.meshes[0].position.y = jumped;
    show(one_axis, 2);
    OA_CHECK(one_axis.software.world.meshes[0].position.x == landed);
    OA_CHECK(one_axis.software.world.meshes[0].position.y == jumped);
}

/// A unit made since the last tick, one whose identity changed, one that
/// changed carrier, and one the picture does not name, stay where the walk
/// put them.
void a_unit_that_did_not_continue_stays_on_the_tick() {
    Picture born;
    place_unit(born, 0, 0);
    show(born, 1);
    born.slots[0].drawn_word = 12;
    place_unit(born, landed, 0);
    show(born, 2);
    OA_CHECK(born.software.world.meshes[0].position.x == landed);

    Picture carried;
    carried.slots[0].carrier = 4;
    place_unit(carried, 0, 0);
    show(carried, 1);
    carried.slots[0].carrier = 9;
    place_unit(carried, landed, 0);
    show(carried, 2);
    OA_CHECK(carried.software.world.meshes[0].position.x == landed);

    Picture unnamed;
    unnamed.slots[0].slot_index = 5;
    place_unit(unnamed, 0, 0);
    show(unnamed, 1);
    place_unit(unnamed, landed, 0);
    show(unnamed, 2);
    OA_CHECK(unnamed.software.world.meshes[0].position.x == landed);

    Picture created;
    created.slots.push_back({});
    created.slots[1].slot_index = 1;
    created.slots[1].drawn_word = 22;
    created.slots[1].pos_x = 99;
    place_unit(created, 0, 0);
    show(created, 1);
    scene::MeshDraw mesh{};
    mesh.id = 1;
    mesh.position.x = landed;
    created.software.world.meshes.clear();
    created.software.world.meshes.push_back(std::move(mesh));
    show(created, 2);
    OA_CHECK(created.software.world.meshes[0].position.x == landed);
    OA_CHECK(created.slots[1].pos_x == 99);
}

/// Scenery is not a unit of the match, so it stays where the walk put it.
void scenery_stays_where_the_walk_put_it() {
    Picture picture;
    place_unit(picture, 0, 0);
    picture.software.world.meshes[0].scenery = true;
    show(picture, 1);
    place_unit(picture, landed, 0);
    picture.software.world.meshes[0].scenery = true;
    show(picture, 2);
    OA_CHECK(picture.software.world.meshes[0].position.x == landed);
}

/// A shot that continues is the same weapon from the same unit, even when
/// another shot begins beside it. An equal list in the other order is not
/// paired by that order.
void shots_pair_by_who_they_are() {
    Picture counted;
    place_shot(counted, 0, 0, 0);
    counted.software.world.projectiles[0].weapon = 1;
    show(counted, 1);
    place_shot(counted, landed, 0, 0);
    counted.software.world.projectiles[0].weapon = 1;
    scene::ProjectileDraw extra{};
    extra.position.x = 99;
    extra.weapon = 2;
    counted.software.world.projectiles.push_back(extra);
    show(counted, 2);
    OA_CHECK(counted.software.world.projectiles[0].position.x == halfway);
    OA_CHECK(counted.software.world.projectiles[1].position.x == 99);

    Picture swapped;
    place_shot(swapped, 0, 0, 0);
    swapped.software.world.projectiles[0].weapon = 1;
    scene::ProjectileDraw other{};
    other.position.x = landed;
    other.weapon = 2;
    swapped.software.world.projectiles.push_back(other);
    show(swapped, 1);
    scene::ProjectileDraw first{};
    first.position.x = still_blended;
    first.weapon = 2;
    scene::ProjectileDraw second{};
    second.position.x = landed;
    second.weapon = 1;
    swapped.software.world.projectiles.clear();
    swapped.software.world.projectiles.push_back(first);
    swapped.software.world.projectiles.push_back(second);
    show(swapped, 2);
    // B went from 32 map pixels to 64. A went from 0 to 32. Half of each.
    OA_CHECK(swapped.software.world.projectiles[0].position.x == (48 << 16));
    OA_CHECK(swapped.software.world.projectiles[1].position.x == halfway);
}

/// Copies the piece samples a test hands the picture.
void copy_samples(void* context, uint32_t, std::vector<app::PieceSample>& out) {
    out = *static_cast<const std::vector<app::PieceSample>*>(context);
}

/// Points one mesh piece at a vertex the walk stored.
void arm_piece(Picture& picture, scene::FixedPoint vertex) {
    auto& world = picture.software.world;
    if (world.points.empty())
        world.points.emplace_back();
    world.points[0].clear();
    world.points[0].push_back(vertex);
    if (world.mesh_pieces.empty())
        world.mesh_pieces.emplace_back();
    world.mesh_pieces[0].points =
        std::span<const scene::FixedPoint>(world.points[0].data(), world.points[0].size());
    world.meshes[0].first_piece = 0;
    world.meshes[0].piece_count = 1;
}

/// A piece whose rate lands on the tick's angle is part of the way along that turn.
void a_spinning_piece_follows_its_rate() {
    Picture picture;
    std::vector<app::PieceSample> samples(1);
    samples[0].speed_xy = 0x8000;
    place_unit(picture, 0, 0);
    arm_piece(picture, {65536, 0, 0});
    app::show_between_ticks(picture.software, picture.slots, 1, 0, copy_samples, &samples);

    samples[0].xy = static_cast<int16_t>(0x8000);
    samples[0].speed_xy = 0x8000;
    place_unit(picture, 0, 0);
    arm_piece(picture, {65536, 0, 0});
    app::show_between_ticks(picture.software, picture.slots, 2, 0, copy_samples, &samples);
    const auto& point = picture.software.world.mesh_pieces[0].points[0];
    // Half of a half turn, a quarter back from the landed angle, about the centre.
    OA_CHECK(point.x == 0);
    OA_CHECK(point.y == -65536);
    OA_CHECK(point.z == 0);

    picture.software.world.points[0][0].x = 1;
    app::show_between_ticks(picture.software, picture.slots, 2, 0, copy_samples, &samples);
    OA_CHECK(picture.software.world.mesh_pieces[0].points[0].x == 0);
    OA_CHECK(picture.software.world.mesh_pieces[0].points[0].y == -65536);
}

/// A piece set at once keeps the tick's angle. Its centre still moves between the ticks.
void a_piece_set_at_once_keeps_its_angle() {
    Picture picture;
    std::vector<app::PieceSample> samples(1);
    samples[0].speed_xy = 0x8000;
    place_unit(picture, 0, 0);
    arm_piece(picture, {65536, 0, 0});
    app::show_between_ticks(picture.software, picture.slots, 1, 0, copy_samples, &samples);

    samples[0].xy = 100;
    samples[0].speed_xy = 0x8000;
    samples[0].centre_x = landed;
    place_unit(picture, 0, 0);
    arm_piece(picture, {landed + 65536, 0, 0});
    app::show_between_ticks(picture.software, picture.slots, 2, 0, copy_samples, &samples);
    const auto& point = picture.software.world.mesh_pieces[0].points[0];
    OA_CHECK(point.x == halfway + 65536);
    OA_CHECK(point.y == 0);
    OA_CHECK(point.z == 0);
}

/// A unit on another takes that other's shown place plus the offset the tick left.
void a_carried_unit_takes_its_carriers_place() {
    Picture picture;
    picture.slots.resize(2);
    picture.slots[0].slot_index = 0;
    picture.slots[0].drawn_word = 11;
    picture.slots[0].pos_x = 99;
    picture.slots[1].slot_index = 1;
    picture.slots[1].drawn_word = 12;
    picture.slots[1].pos_x = 99;
    constexpr uint32_t base = 0x10000;
    const auto stride = static_cast<uint32_t>(sizeof(oa::kingdoms::KingdomsUnit));
    picture.slots[0].carrier = base + stride;

    scene::MeshDraw cargo{};
    cargo.id = 0;
    scene::MeshDraw carrier{};
    carrier.id = 1;
    picture.software.world.meshes = {cargo, carrier};
    app::show_between_ticks(picture.software, picture.slots, 1, base);

    picture.software.world.meshes = {cargo, carrier};
    picture.software.world.meshes[1].position.x = landed;
    app::show_between_ticks(picture.software, picture.slots, 2, base);
    OA_CHECK(picture.software.world.meshes[1].position.x == halfway);
    OA_CHECK(picture.software.world.meshes[0].position.x == -(16 << 16));
    OA_CHECK(picture.slots[0].pos_x == 99);
    OA_CHECK(picture.slots[1].pos_x == 99);
}

/// A bar and a ring drawn on a unit stand where that unit is shown.
void a_ring_and_a_bar_follow_the_unit() {
    Picture picture;
    place_unit(picture, 0, 0);
    scene::SpriteDraw bar{};
    bar.key = 7;
    bar.world_position = scene::FixedPoint{0, 0, 0};
    picture.software.world.sprites.push_back(bar);
    picture.software.world.labels.push_back(0);
    scene::PathPoint ring{};
    picture.software.world.path_points.push_back(ring);
    show(picture, 1);

    place_unit(picture, landed, 0);
    bar.place = {32, 0};
    bar.world_position = scene::FixedPoint{landed, 0, 0};
    picture.software.world.sprites = {bar};
    picture.software.world.labels = {0};
    ring.place = {32, 0};
    ring.world = {landed, 0, 0};
    picture.software.world.path_points = {ring};
    show(picture, 2);
    OA_CHECK(picture.software.world.meshes[0].position.x == halfway);
    OA_CHECK(picture.software.world.sprites[0].place.x == 16);
    OA_CHECK(picture.software.world.sprites[0].world_position->x == halfway);
    OA_CHECK(picture.software.world.path_points[0].place.x == 16);
    OA_CHECK(picture.software.world.path_points[0].world.x == halfway);
}

/// A picture that did not move, and a fragment counted from the corner, keep
/// one world point while the view scrolls.
void a_still_picture_keeps_its_ground_when_the_view_scrolls() {
    Picture picture;
    scene::SpriteDraw sprite{};
    sprite.key = 3;
    sprite.place = {10, 4};
    sprite.world_position = scene::FixedPoint{10 << 16, 0, 4 << 16};
    picture.software.world.sprites.push_back(sprite);
    scene::LineDraw mark{};
    mark.x0 = 10;
    mark.y0 = 4;
    mark.x1 = 12;
    mark.y1 = 6;
    picture.software.world.lines.push_back(mark);
    scene::FragmentDraw fragment{};
    fragment.position = {10 << 16, 5, 0};
    picture.software.world.fragments.push_back(fragment);
    show(picture, 1);

    picture.software.world.view.camera_x = 32;
    picture.software.world.sprites[0].place = {-22, 4};
    picture.software.world.sprites[0].world_position = scene::FixedPoint{10 << 16, 0, 4 << 16};
    picture.software.world.lines[0].x0 = -22;
    picture.software.world.lines[0].x1 = -20;
    picture.software.world.fragments[0].position.x = (10 << 16) - (32 << 16);
    show(picture, 2);
    OA_CHECK(picture.software.world.view.camera_x == 16);
    OA_CHECK(picture.software.world.sprites[0].place.x == -6);
    OA_CHECK(picture.software.world.sprites[0].place.y == 4);
    OA_CHECK(picture.software.world.sprites[0].world_position->x == (10 << 16));
    OA_CHECK(picture.software.world.lines[0].x0 == -6);
    OA_CHECK(picture.software.world.lines[0].x1 == -4);
    OA_CHECK(picture.software.world.fragments[0].position.x == -(6 << 16));
    OA_CHECK(picture.software.world.fragments[0].position.y == 5);
}

/// Debris and a spark stand halfway, and the spark's square moves with it.
void debris_and_sparks_stand_halfway() {
    Picture picture;
    scene::DebrisDraw debris{};
    picture.software.world.debris.push_back(debris);
    scene::ParticleDraw spark{};
    picture.software.world.spatial_particles.push_back(spark);
    scene::SquareDraw square{};
    square.right = 2;
    square.bottom = 2;
    picture.software.world.squares.push_back(square);
    show(picture, 1);

    picture.software.world.debris[0].origin.x = landed;
    picture.software.world.debris[0].body.turn.xy = quarter_turn;
    picture.software.world.spatial_particles[0].position.x = landed;
    picture.software.world.squares[0].left = 32;
    picture.software.world.squares[0].right = 34;
    show(picture, 2);
    OA_CHECK(picture.software.world.debris[0].origin.x == halfway);
    OA_CHECK(picture.software.world.debris[0].body.turn.xy == eighth_turn);
    OA_CHECK(picture.software.world.spatial_particles[0].position.x == halfway);
    OA_CHECK(picture.software.world.squares[0].left == 16);
    OA_CHECK(picture.software.world.squares[0].right == 18);
}

/// A slot with empty slots before it is found by its index.
void a_slot_with_holes_before_it_still_moves() {
    Picture picture;
    picture.slots.resize(6);
    picture.slots[5].slot_index = 5;
    picture.slots[5].drawn_word = 11;
    picture.slots[5].pos_x = 99;
    place_unit(picture, 0, 0);
    picture.software.world.meshes[0].id = 5;
    show(picture, 1);
    place_unit(picture, landed, 0);
    picture.software.world.meshes[0].id = 5;
    show(picture, 2);
    OA_CHECK(picture.software.world.meshes[0].position.x == halfway);
    OA_CHECK(picture.slots[5].pos_x == 99);
}

/// A fraction set for one picture survives the clock, and the next picture does not.
void a_fraction_set_from_outside_lasts_one_picture() {
    Picture picture;
    app::set_smooth_fraction(picture.software, 0.5F, true);
    app::SmoothClock clock{};
    clock.fixed = true;
    app::note_smooth_fraction(picture.software, clock);
    OA_CHECK(picture.software.between == half_tick);
    OA_CHECK(!picture.software.fraction_stuck);
    app::note_smooth_fraction(picture.software, clock);
    OA_CHECK(picture.software.between == 0x10000);
    OA_CHECK(picture.software.motion_hold);
}

/// A name drawn on a unit, before this walk is copied, moves with that unit.
void a_name_moves_with_the_unit_it_is_drawn_on() {
    Picture picture;
    place_unit(picture, 0, 0);
    show(picture, 1);
    place_unit(picture, 0, 0);
    show(picture, 2);
    picture.slots[0].pos_x = landed;
    const app::PixelShift shift = app::label_shift_at(picture.software, picture.slots, 32, 0, 0, 0);
    OA_CHECK(shift.x == -16);
    OA_CHECK(shift.y == 0);
    const app::PixelShift away =
        app::label_shift_at(picture.software, picture.slots, 400, 400, 0, 0);
    OA_CHECK(away.x == 0);
    OA_CHECK(away.y == 0);
}

/// Off, a whole fraction, and a gap of six ticks show the tick the walk recorded.
void the_current_tick_shows_when_the_picture_does_not_glide() {
    Picture off;
    off.software.smooth = false;
    place_unit(off, 0, 0);
    show(off, 1);
    place_unit(off, landed, 0);
    show(off, 2);
    OA_CHECK(off.software.world.meshes[0].position.x == landed);

    Picture whole;
    whole.software.between = 0x10000;
    place_unit(whole, 0, 0);
    show(whole, 1);
    place_unit(whole, landed, 0);
    show(whole, 2);
    OA_CHECK(whole.software.world.meshes[0].position.x == landed);

    Picture gap;
    place_unit(gap, 0, 0);
    show(gap, 1);
    place_unit(gap, landed, 0);
    show(gap, 7);
    OA_CHECK(gap.software.world.meshes[0].position.x == landed);
}

/// A fixed clock, the switch off, or a pause shows this tick whole. A pause
/// wins over a recording whose fraction would otherwise show the tick before.
void the_fraction_stays_on_the_tick_when_the_picture_is_held() {
    Picture fixed;
    app::SmoothClock clock{};
    clock.fixed = true;
    clock.replay = true;
    clock.replay_fraction = 0.5F;
    app::note_smooth_fraction(fixed.software, clock);
    OA_CHECK(fixed.software.between == 0x10000);
    OA_CHECK(fixed.software.motion_alpha == 1.F);
    OA_CHECK(fixed.software.motion_hold);

    Picture off;
    off.software.smooth = false;
    clock = {};
    clock.replay = true;
    clock.replay_fraction = 0.5F;
    app::note_smooth_fraction(off.software, clock);
    OA_CHECK(off.software.between == 0x10000);

    Picture paused;
    clock = {};
    clock.paused = true;
    clock.replay = true;
    clock.replay_fraction = 0.F;
    app::note_smooth_fraction(paused.software, clock);
    OA_CHECK(paused.software.between == 0x10000);
    OA_CHECK(paused.software.motion_hold);

    Picture replay;
    clock = {};
    clock.replay = true;
    clock.replay_fraction = 0.5F;
    app::note_smooth_fraction(replay.software, clock);
    OA_CHECK(replay.software.between == half_tick);
    OA_CHECK(replay.software.motion_alpha == 0.5F);
    OA_CHECK(!replay.software.motion_hold);
}

} // namespace

int main() {
    a_picture_between_two_ticks_stands_halfway();
    the_camera_stands_halfway();
    the_fog_reaches_as_far_as_the_view_moves_back();
    a_jump_shows_the_landing_place();
    a_unit_that_did_not_continue_stays_on_the_tick();
    scenery_stays_where_the_walk_put_it();
    shots_pair_by_who_they_are();
    a_spinning_piece_follows_its_rate();
    a_piece_set_at_once_keeps_its_angle();
    a_carried_unit_takes_its_carriers_place();
    a_ring_and_a_bar_follow_the_unit();
    a_still_picture_keeps_its_ground_when_the_view_scrolls();
    debris_and_sparks_stand_halfway();
    a_slot_with_holes_before_it_still_moves();
    the_current_tick_shows_when_the_picture_does_not_glide();
    the_fraction_stays_on_the_tick_when_the_picture_is_held();
    a_fraction_set_from_outside_lasts_one_picture();
    a_name_moves_with_the_unit_it_is_drawn_on();
    return oa::test::check_exit_status();
}
