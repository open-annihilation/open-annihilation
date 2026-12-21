// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared camera actions, the turned pick, and the refusal. The checks
// read the pose the battle reports.

#include "oa/kingdoms/present/live/battle_camera.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::app::GroundLiveCamera;
using oa::app::GroundPath;
using oa::app::GroundPresenter;
using oa::app::GroundView;
using oa::app::GroundWindow;
using oa::app::TurnQuery;
using oa::app::aimed_camera;
using oa::app::arm_live;
using oa::app::command_is_fail_full_3d;
using oa::app::draw_mode_kind;
using oa::app::live_graphics_ready;
using oa::app::live_presenter;
using oa::app::live_turn;
using oa::app::need_device;
using oa::app::renderer_live_camera::Matrix;
using oa::app::renderer_live_camera::screen_point;
using oa::app::renderer_live_camera::world_at_height;
using oa::app::should_probe;
using oa::app::shown_view;
using oa::app::turned_decision;
using oa::kingdoms::present::live::BattleIo;
using oa::kingdoms::present::live::Cell;
using oa::kingdoms::present::live::Corner;
using oa::kingdoms::present::live::HeadlessIn;
using oa::kingdoms::present::live::HeadlessOut;
using oa::kingdoms::present::live::PickWrite;
using oa::kingdoms::present::live::Point;
using oa::kingdoms::present::live::Pose;
using oa::kingdoms::present::live::ScreenUnit;
using oa::kingdoms::present::live::Support;
using oa::kingdoms::present::live::absent;
using oa::kingdoms::present::live::allowance_pending;
using oa::kingdoms::present::live::battle_frame_takes;
using oa::kingdoms::present::live::battle_matrix;
using oa::kingdoms::present::live::battle_view_matrix;
using oa::kingdoms::present::live::camera_chords;
using oa::kingdoms::present::live::camera_or_classic;
using oa::kingdoms::present::live::camera_turned;
using oa::kingdoms::present::live::cell_of_fixed;
using oa::kingdoms::present::live::choose;
using oa::kingdoms::present::live::claim_code;
using oa::kingdoms::present::live::edge_span;
using oa::kingdoms::present::live::either;
using oa::kingdoms::present::live::fixed_of_pixel;
using oa::kingdoms::present::live::flag_set;
using oa::kingdoms::present::live::footprint_hit;
using oa::kingdoms::present::live::footprint_hit_battle;
using oa::kingdoms::present::live::frame_allowance;
using oa::kingdoms::present::live::frame_rejected;
using oa::kingdoms::present::live::headless_code;
using oa::kingdoms::present::live::headless_point_rejected;
using oa::kingdoms::present::live::height_at_pixel;
using oa::kingdoms::present::live::inside_span;
using oa::kingdoms::present::live::keys_keep;
using oa::kingdoms::present::live::kind_key;
using oa::kingdoms::present::live::kind_move;
using oa::kingdoms::present::live::kind_pad;
using oa::kingdoms::present::live::kind_press;
using oa::kingdoms::present::live::kind_release;
using oa::kingdoms::present::live::kind_wheel;
using oa::kingdoms::present::live::layered_choice;
using oa::kingdoms::present::live::map_headless;
using oa::kingdoms::present::live::marks_or_zero;
using oa::kingdoms::present::live::matched_action;
using oa::kingdoms::present::live::next_slot;
using oa::kingdoms::present::live::note_refusal;
using oa::kingdoms::present::live::pick_turned;
using oa::kingdoms::present::live::pose_of;
using oa::kingdoms::present::live::refused_message;
using oa::kingdoms::present::live::report_unit_screens;
using oa::kingdoms::present::live::screen_unit;
using oa::kingdoms::present::live::slot_at;
using oa::kingdoms::present::live::slot_in_range;
using oa::kingdoms::present::live::store_headless;
using oa::kingdoms::present::live::store_pose;
using oa::kingdoms::present::live::take_battle_camera;
using oa::kingdoms::present::live::take_picture_input;
using oa::kingdoms::present::live::tell_keep;
using oa::kingdoms::present::live::turn_radar;
using oa::kingdoms::present::live::turned_edge;
using oa::kingdoms::present::live::unit_is_alive;
using oa::kingdoms::present::live::view_centre;
using oa::kingdoms::present::live::view_offset;
using oa::kingdoms::present::live::write_order_cell;
using oa::kingdoms::present::live::write_pose;
using oa::kingdoms::present::live::write_turned_pose;
namespace live = oa::kingdoms::present::live;

bool near(float left, float right, float tolerance = 0.001F) {
    return std::fabs(left - right) < tolerance;
}

int flat_height(int32_t, int32_t) {
    return 8;
}

struct PlotCell {
    int height{};
};

struct Rig {
    GroundLiveCamera camera{};
    bool orbiting{};
    int32_t orbit_x{};
    int32_t orbit_y{};
    bool told{};
    std::ostringstream report;
    std::vector<Point> samples;
    int calls{};

    BattleIo io(int kind) {
        BattleIo event{};
        event.camera = &camera;
        event.orbiting = &orbiting;
        event.orbit_x = &orbit_x;
        event.orbit_y = &orbit_y;
        event.told = &told;
        event.graphics = true;
        event.layered = true;
        event.report = &report;
        event.kind = kind;
        event.play_x2 = 511;
        event.play_y2 = 431;
        return event;
    }

    auto height() {
        return [&](int32_t, int32_t) {
            ++calls;
            return 8;
        };
    }

    auto climbing() {
        return [&](int32_t, int32_t) { return calls++; };
    }

    static std::string_view find_key(int32_t code) {
        if (code == 0)
            return "Bound";
        if (code == 13)
            return "SelectUnits";
        return {};
    }

    auto sample() {
        return [&](Point point) { samples.push_back(point); };
    }

    bool take(BattleIo event) { return take_battle_camera(event, height(), find_key, sample()); }
};

void expect_calls(int calls, int expected) {
    if (calls != expected)
        std::fprintf(stderr, "height calls %d, expected %d\n", calls, expected);
    OA_CHECK(calls == expected);
}

void picture_actions_and_projection() {
    Pose pose{};
    OA_CHECK(!take_picture_input(
        pose, "camera.nope", 1, 2, 1, 256, 216, 8, 100, 180, 100, 150, 8, nullptr
    ));
    OA_CHECK(pose.yaw_degrees == 0.0F);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(take_picture_input(
        pose, "pointer.camera-orbit", nan, 4, 0, 256, 216, 8, 100, 180, 0, 0, 0, nullptr
    ));
    OA_CHECK(pose.yaw_degrees == 0.0F);
    OA_CHECK(pose.pitch_degrees == 0.0F);
    OA_CHECK(take_picture_input(
        pose, "pointer.camera-orbit", 10, 4, 0, 256, 216, 8, 100, 180, 0, 0, 0, nullptr
    ));
    OA_CHECK(near(pose.yaw_degrees, 10));
    OA_CHECK(near(pose.pitch_degrees, 4));
    OA_CHECK(!pose.unlocked);

    Pose locked = pose;
    OA_CHECK(take_picture_input(
        locked, "pointer.camera-orbit", 100, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr
    ));
    OA_CHECK(near(locked.yaw_degrees, 45));
    OA_CHECK(near(locked.pitch_degrees, 20));
    Pose negative{};
    OA_CHECK(take_picture_input(
        negative, "pointer.camera-orbit", -100, -100, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr
    ));
    OA_CHECK(near(negative.yaw_degrees, -45));
    OA_CHECK(near(negative.pitch_degrees, -20));

    Pose wide{};
    OA_CHECK(take_picture_input(wide, "camera.unlocked", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr));
    OA_CHECK(wide.unlocked);
    OA_CHECK(
        take_picture_input(wide, "pointer.camera-orbit", 50, 25, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr)
    );
    OA_CHECK(near(wide.yaw_degrees, 50));
    OA_CHECK(wide.pitch_degrees > 21.0F);
    OA_CHECK(wide.pitch_degrees < 22.0F);
    OA_CHECK(near(wide.pitch_degrees, 85.0F - 63.4349488F));
    Pose wrapped = wide;
    OA_CHECK(take_picture_input(
        wrapped, "pointer.camera-orbit", 150, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr
    ));
    OA_CHECK(near(wrapped.yaw_degrees, -160));
    OA_CHECK(take_picture_input(wide, "camera.unlocked", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr));
    OA_CHECK(!wide.unlocked);

    OA_CHECK(!take_picture_input(
        pose, "camera.zoom-in", 0, 0, 0, 256, 216, 8, 100, 180, 100, 150, 8, nullptr
    ));
    OA_CHECK(!take_picture_input(
        pose, "camera.zoom-out", 0, 0, nan, 256, 216, 8, 100, 180, 100, 150, 8, nullptr
    ));
    OA_CHECK(!take_picture_input(
        pose, "camera.zoom-in", 0, 0, 1, 256, 216, 8, 100, 180, 100, 150, nan, nullptr
    ));
    OA_CHECK(near(pose.zoom, 1));
    OA_CHECK(pose.focus_dx == 0.0F && pose.focus_dz == 0.0F);

    Matrix before{};
    OA_CHECK(battle_matrix(pose, 256, 216, 8, 100, 180, before));
    float world_x = 0;
    float world_z = 0;
    OA_CHECK(world_at_height(before, 100, 150, 8, world_x, world_z));
    std::ostringstream reset_report;
    OA_CHECK(take_picture_input(
        pose, "camera.zoom-in", 0, 0, 1, 256, 216, 8, 100, 180, 100, 150, 8, &reset_report
    ));
    OA_CHECK(near(pose.zoom, 1.15F));
    OA_CHECK(!(pose.focus_dx == 0.0F && pose.focus_dz == 0.0F));
    Matrix after{};
    OA_CHECK(battle_matrix(pose, 256, 216, 8, 100, 180, after));
    float again_x = 0;
    float again_z = 0;
    OA_CHECK(world_at_height(after, 100, 150, 8, again_x, again_z));
    OA_CHECK(near(world_x, again_x, 0.05F));
    OA_CHECK(near(world_z, again_z, 0.05F));
    const float zoomed = pose.zoom;
    OA_CHECK(take_picture_input(
        pose, "camera.zoom-out", 0, 0, 1, 256, 216, 8, 100, 180, 100, 150, 8, nullptr
    ));
    OA_CHECK(pose.zoom < zoomed);

    Pose flat{};
    flat.zoom = 0;
    Matrix flat_matrix{};
    Matrix classic_matrix{};
    OA_CHECK(battle_matrix(flat, 256, 216, 8, 100, 180, flat_matrix));
    OA_CHECK(battle_matrix(Pose{}, 256, 216, 8, 100, 180, classic_matrix));
    OA_CHECK(flat_matrix == classic_matrix);
    Pose negative_zoom{};
    negative_zoom.zoom = -1;
    Matrix negative_matrix{};
    OA_CHECK(battle_matrix(negative_zoom, 256, 216, 8, 100, 180, negative_matrix));
    OA_CHECK(negative_matrix == classic_matrix);
    Pose half{};
    half.zoom = 0.5F;
    Matrix half_matrix{};
    OA_CHECK(battle_matrix(half, 256, 216, 8, 100, 180, half_matrix));
    OA_CHECK(half_matrix != classic_matrix);

    const float focus_z = 216.0F + 8.0F * 0.5F;
    const auto centre = screen_point(classic_matrix, 256, 8, focus_z);
    OA_CHECK(centre[0] == 100);
    OA_CHECK(centre[1] == 180);
    Pose yawed{};
    yawed.yaw_degrees = -10;
    Matrix yawed_matrix{};
    OA_CHECK(battle_matrix(yawed, 256, 216, 8, 100, 180, yawed_matrix));
    OA_CHECK(yawed_matrix != classic_matrix);
    Pose broken{};
    broken.yaw_degrees = nan;
    Matrix unused{};
    OA_CHECK(!battle_matrix(broken, 256, 216, 8, 100, 180, unused));

    pose.yaw_degrees = 9;
    OA_CHECK(
        take_picture_input(pose, "camera.classic-view", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, nullptr)
    );
    OA_CHECK(pose.yaw_degrees == 0.0F);
    OA_CHECK(near(pose.zoom, 1));
    pose.yaw_degrees = 9;
    OA_CHECK(take_picture_input(
        pose, "camera.classic-view", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, &reset_report
    ));
    OA_CHECK(reset_report.str().find("Reset view: classic projection.") != std::string::npos);
    OA_CHECK(pose.yaw_degrees == 0.0F);
}

void small_helpers() {
    OA_CHECK(edge_span(0, 511) == 512);
    OA_CHECK(!either(false, false));
    OA_CHECK(either(true, false));
    OA_CHECK(either(false, true));
    OA_CHECK(!battle_frame_takes(kind_pad));
    OA_CHECK(battle_frame_takes(kind_wheel));
    OA_CHECK(battle_frame_takes(kind_key));
    OA_CHECK(!frame_rejected(true, true));
    OA_CHECK(frame_rejected(false, true));
    OA_CHECK(frame_rejected(true, false));
    OA_CHECK(claim_code(kind_wheel, 'r', true, false, false) == 0);
    OA_CHECK(claim_code(kind_key, 'r', true, true, true) == 0);
    OA_CHECK(claim_code(kind_key, 'a', true, false, false) == 0);
    OA_CHECK(claim_code(kind_key, 'z', true, false, false) == 0);
    OA_CHECK(claim_code(kind_key, 'R', true, false, false) == 0);
    OA_CHECK(claim_code(kind_key, 'Z', true, false, false) == 0);
    OA_CHECK(claim_code(kind_key, '`', true, false, false) == '`');
    OA_CHECK(
        claim_code(kind_key, 'r', false, true, true) == live::control_shift_letter + ('r' - 'a')
    );
    OA_CHECK(claim_code(kind_key, 'r', false, false, true) == live::control_letter + ('r' - 'a'));
    OA_CHECK(claim_code(kind_key, 'r', false, true, false) == 'R');
    OA_CHECK(claim_code(kind_key, 'r', false, false, false) == 'r');
    OA_CHECK(claim_code(kind_key, 13, true, false, false) == 13);
    OA_CHECK(!flag_set(0));
    OA_CHECK(flag_set(1));
    OA_CHECK(absent(static_cast<const void*>(nullptr)));
    int alive = 1;
    OA_CHECK(!absent(&alive));
    const GroundLiveCamera* missing = nullptr;
    OA_CHECK(!camera_turned(missing));
    GroundLiveCamera classic{};
    OA_CHECK(!camera_turned(classic));
    OA_CHECK(!camera_turned(&classic));
    classic.unlocked = true;
    OA_CHECK(!camera_turned(classic));
    classic.yaw_degrees = 1;
    OA_CHECK(camera_turned(&classic));
    OA_CHECK(camera_or_classic(nullptr).yaw_degrees == 0.0F);
    OA_CHECK(camera_or_classic(&classic).yaw_degrees == 1.0F);
    OA_CHECK(inside_span(1, 1, 0, 0, 2, 2));
    OA_CHECK(!inside_span(-1, 1, 0, 0, 2, 2));
    OA_CHECK(!inside_span(1, 3, 0, 0, 2, 2));
    OA_CHECK(inside_span(0, 0, 0, 0, 2, 2));
    OA_CHECK(inside_span(2, 2, 0, 0, 2, 2));
    const int layered = static_cast<int>(GroundPath::layered);
    OA_CHECK(layered_choice(layered, layered));
    OA_CHECK(!layered_choice(layered, layered + 1));
    OA_CHECK(view_offset(10, 3) == 7);
    OA_CHECK(!keys_keep(0, "Bound"));
    OA_CHECK(!keys_keep(13, {}));
    OA_CHECK(keys_keep(13, "SelectUnits"));
    OA_CHECK(!tell_keep(nullptr, 13, "SelectUnits"));
    std::ostringstream kept;
    OA_CHECK(!tell_keep(&kept, 13, "SelectUnits"));
    OA_CHECK(kept.str() == "Keys binding keeps 13: SelectUnits.\n");
    OA_CHECK(headless_code(live::input_pad_down, live::input_pad_down, 9, 4) == 4);
    OA_CHECK(headless_code(live::input_pad_up, live::input_pad_down, 9, 4) == 4);
    OA_CHECK(headless_code(live::input_key_down, live::input_pad_down, 9, 4) == 9);
    OA_CHECK(!headless_point_rejected(false, 1, 0));
    OA_CHECK(!headless_point_rejected(true, 0, 0));
    OA_CHECK(headless_point_rejected(true, 1, 0));
    OA_CHECK(next_slot(4) == 5);
    OA_CHECK(slot_in_range(2, 2, 4));
    OA_CHECK(slot_in_range(4, 2, 4));
    OA_CHECK(!slot_in_range(1, 2, 4));
    OA_CHECK(!slot_in_range(5, 2, 4));
    OA_CHECK(slot_at(10, 2) == 12);
    OA_CHECK(marks_or_zero(false, 7) == 0);
    OA_CHECK(marks_or_zero(true, 7) == 7);
    OA_CHECK(unit_is_alive(live::unit_alive, 1));
    OA_CHECK(!unit_is_alive(live::unit_alive, 0));
    OA_CHECK(!unit_is_alive(0, 1));
    OA_CHECK(cell_of_fixed(16 << 16) == 1);
    OA_CHECK(cell_of_fixed(98304) == 0);
    OA_CHECK(fixed_of_pixel(1.5F) == 98304);
    PlotCell cells[4] = {{0}, {9}, {0}, {11}};
    auto plot = [&](Cell cell) -> const PlotCell* {
        if (cell.x < 0 || cell.z < 0)
            return &cells[3];
        if (cell.x == 1 && cell.z == 1)
            return &cells[1];
        return nullptr;
    };
    OA_CHECK(height_at_pixel(plot, -1, 5) == 0);
    OA_CHECK(height_at_pixel(plot, 5, -1) == 0);
    OA_CHECK(height_at_pixel(plot, -1, -1) == 0);
    OA_CHECK(height_at_pixel(plot, 0, 0) == 0);
    OA_CHECK(height_at_pixel(plot, 16, 16) == 9);
    OA_CHECK(frame_allowance().empty());
    OA_CHECK(!allowance_pending());
    const auto decision = choose(false, Support{true});
    OA_CHECK(!decision.live && !decision.refused);
    const auto refused = choose(true, Support{false});
    OA_CHECK(!refused.live && refused.refused);
    OA_CHECK(refused.message == refused_message);
    const auto accepted = choose(true, Support{true});
    OA_CHECK(accepted.live && !accepted.refused);
}

void shell_choice() {
    GroundWindow window{};
    const auto bare = aimed_camera(nullptr, nullptr);
    OA_CHECK(near(bare.yaw, 22));
    OA_CHECK(near(bare.pitch, -10));
    OA_CHECK(near(bare.zoom, 1.75F));
    const auto desktop = aimed_camera(nullptr, &window);
    OA_CHECK(near(desktop.yaw, -12));
    OA_CHECK(near(desktop.pitch, -2));
    OA_CHECK(near(desktop.zoom, 1.3F));
    GroundLiveCamera camera{};
    camera.yaw_degrees = 3;
    camera.pitch_degrees = 4;
    camera.unlocked = true;
    camera.focus_dx = 5;
    camera.focus_dz = -6;
    camera.zoom = 0;
    const auto kept = aimed_camera(&camera, &window);
    OA_CHECK(near(kept.yaw, 3));
    OA_CHECK(near(kept.pitch, 4));
    OA_CHECK(kept.unlocked);
    OA_CHECK(near(kept.focus_dx, 5));
    OA_CHECK(near(kept.focus_dz, -6));
    OA_CHECK(near(kept.zoom, 1.3F));
    camera.zoom = 2;
    OA_CHECK(near(aimed_camera(&camera, &window).zoom, 2));
    camera.zoom = -1;
    OA_CHECK(near(aimed_camera(&camera, &window).zoom, 1.3F));

    OA_CHECK(live_turn(true, nullptr));
    OA_CHECK(!live_turn(false, nullptr));
    GroundLiveCamera classic{};
    OA_CHECK(!live_turn(false, &classic));
    OA_CHECK(live_turn(true, &classic));
    classic.pitch_degrees = 1;
    OA_CHECK(live_turn(false, &classic));
    classic = {};
    classic.zoom = 2;
    OA_CHECK(live_turn(false, &classic));
    classic = {};
    classic.focus_dx = 1;
    OA_CHECK(live_turn(false, &classic));
    classic = {};
    classic.focus_dz = 1;
    OA_CHECK(live_turn(false, &classic));
    classic = {};
    classic.unlocked = true;
    OA_CHECK(!live_turn(false, &classic));
    OA_CHECK(live_graphics_ready(true));
    OA_CHECK(!live_graphics_ready(false));
    GroundPresenter presenter{};
    presenter.graphics = true;
    OA_CHECK(!live_presenter(presenter, false).graphics);
    OA_CHECK(live_presenter(presenter, true).graphics);

    TurnQuery query{};
    query.diagnostic = true;
    query.camera_turned = true;
    OA_CHECK(!turned_decision(query).refused);
    query = {};
    OA_CHECK(!turned_decision(query).classic);
    query.camera_turned = true;
    query.graphics = true;
    query.device_passed = true;
    OA_CHECK(!turned_decision(query).refused);
    query.device_passed = false;
    OA_CHECK(turned_decision(query).classic && turned_decision(query).refused);
    query.graphics = false;
    query.device_passed = true;
    OA_CHECK(turned_decision(query).refused);
    OA_CHECK(!need_device(true, true));
    OA_CHECK(need_device(false, true));
    OA_CHECK(!need_device(false, false));
    OA_CHECK(!should_probe(false, true, false));
    OA_CHECK(should_probe(false, true, true));
    OA_CHECK(!should_probe(true, true, true));
    OA_CHECK(command_is_fail_full_3d("--fail-full-3d-check"));
    OA_CHECK(!command_is_fail_full_3d("--renderer=full-3d"));
    OA_CHECK(draw_mode_kind(true, true, 7, true, 0, 3) == 0);
    OA_CHECK(draw_mode_kind(false, true, 7, true, 0, 3) == 7);
    OA_CHECK(draw_mode_kind(false, false, 7, true, 0, 3) == 3);
    OA_CHECK(draw_mode_kind(false, false, 7, false, 0, 3) == 0);

    GroundLiveCamera posed{};
    posed.yaw_degrees = 4;
    GroundView ground{};
    ground.live_camera = &posed;
    bool refused = false;
    ground.live_refused = &refused;
    const auto dropped = shown_view(ground, true, true);
    OA_CHECK(dropped.live_camera == nullptr);
    OA_CHECK(refused);
    refused = false;
    GroundView quiet{};
    quiet.live_camera = &posed;
    OA_CHECK(shown_view(quiet, false, true).live_camera == &posed);
    OA_CHECK(!refused);
    OA_CHECK(shown_view(ground, false, false).live_camera == &posed);
    OA_CHECK(!refused);
    GroundView armed{};
    bool flag = false;
    OA_CHECK(arm_live(armed, &posed, true, &flag));
    OA_CHECK(armed.live_camera == &posed);
    OA_CHECK(armed.live_refused == &flag);
    GroundView skipped{};
    OA_CHECK(arm_live(skipped, &posed, false, &flag));
    OA_CHECK(skipped.live_camera == nullptr);
    OA_CHECK(skipped.live_refused == &flag);
}

void pose_lines_and_refusal() {
    GroundLiveCamera camera{};
    std::ostringstream report;
    OA_CHECK(!write_turned_pose(camera, report));
    OA_CHECK(report.str().empty());
    camera.yaw_degrees = 10;
    camera.unlocked = true;
    OA_CHECK(write_turned_pose(camera, report));
    OA_CHECK(report.str().find("unlocked 1") != std::string::npos);
    const Pose stored = pose_of(camera);
    GroundLiveCamera copy{};
    store_pose(copy, stored);
    OA_CHECK(copy.yaw_degrees == 10.0F);
    OA_CHECK(copy.unlocked);
    GroundPresenter presenter{};
    presenter.graphics = true;
    bool told = false;
    note_refusal(camera, presenter, told, nullptr);
    OA_CHECK(told);
    OA_CHECK(!presenter.graphics);
    OA_CHECK(camera.yaw_degrees == 0.0F);
    camera.yaw_degrees = 5;
    presenter.graphics = true;
    note_refusal(camera, presenter, told, &report);
    OA_CHECK(camera.yaw_degrees == 5.0F);
    OA_CHECK(presenter.graphics);
    told = false;
    note_refusal(camera, presenter, told, &report);
    OA_CHECK(camera.yaw_degrees == 0.0F);
    OA_CHECK(report.str().find(refused_message) != std::string::npos);
    OA_CHECK(report.str().find("Camera yaw 0") != std::string::npos);
}

void shared_chords_and_battle_input() {
    const auto chords = camera_chords();
    OA_CHECK(chords.size() == 6);
    for (const auto& chord : chords)
        OA_CHECK(chord.parsed);
    OA_CHECK(chords[0].action == "pointer.camera-orbit");
    OA_CHECK(chords[1].action == "pointer.camera-orbit");
    OA_CHECK(chords[0].chord.button == live::chord_left);
    OA_CHECK(chords[1].chord.button == live::chord_middle);
    OA_CHECK(chords[0].chord.button != chords[1].chord.button);
    OA_CHECK(chords[2].action == "camera.zoom-in");
    OA_CHECK(chords[2].chord.wheel > 0);
    OA_CHECK(chords[3].action == "camera.zoom-out");
    OA_CHECK(chords[3].chord.wheel < 0);
    OA_CHECK(chords[4].action == "camera.classic-view");
    OA_CHECK(chords[4].chord.scancode == 21);
    OA_CHECK(chords[5].action == "camera.unlocked");
    OA_CHECK(chords[5].chord.scancode == 24);

    Rig rig{};
    BattleIo bare = rig.io(kind_press);
    bare.camera = nullptr;
    OA_CHECK(!rig.take(bare));
    bare = rig.io(kind_press);
    bare.orbiting = nullptr;
    OA_CHECK(!rig.take(bare));
    bare = rig.io(kind_press);
    bare.orbit_x = nullptr;
    OA_CHECK(!rig.take(bare));
    bare = rig.io(kind_press);
    bare.orbit_y = nullptr;
    OA_CHECK(!rig.take(bare));
    bare = rig.io(kind_press);
    bare.told = nullptr;
    OA_CHECK(!rig.take(bare));

    BattleIo press = rig.io(kind_press);
    press.alt = true;
    press.x = 200;
    press.y = 200;
    OA_CHECK(matched_action(press) == "pointer.camera-orbit");
    OA_CHECK(rig.take(press));
    OA_CHECK(rig.orbiting);
    OA_CHECK(rig.orbit_x == 200);
    OA_CHECK(rig.camera.yaw_degrees == 0.0F);
    BattleIo plain = rig.io(kind_press);
    plain.x = 200;
    OA_CHECK(matched_action(plain).empty());
    BattleIo middle = rig.io(kind_press);
    middle.alt = true;
    middle.middle = true;
    OA_CHECK(matched_action(middle) == "pointer.camera-orbit");
    BattleIo moved = rig.io(kind_move);
    moved.x = 240;
    moved.y = 216;
    OA_CHECK(rig.take(moved));
    OA_CHECK(near(rig.camera.yaw_degrees, 10));
    OA_CHECK(near(rig.camera.pitch_degrees, 4));
    OA_CHECK(rig.orbit_x == 240);
    OA_CHECK(rig.report.str().find("Camera yaw ") != std::string::npos);
    BattleIo right_up = rig.io(kind_release);
    right_up.right = true;
    OA_CHECK(!rig.take(right_up));
    OA_CHECK(rig.orbiting);
    BattleIo left_up = rig.io(kind_release);
    OA_CHECK(rig.take(left_up));
    OA_CHECK(!rig.orbiting);
    OA_CHECK(matched_action(rig.io(kind_move)).empty());
    OA_CHECK(matched_action(rig.io(kind_release)).empty());

    BattleIo wheel = rig.io(kind_wheel);
    wheel.notches = 1;
    wheel.x = 100;
    wheel.y = 150;
    OA_CHECK(matched_action(wheel) == "camera.zoom-in");
    rig.calls = 0;
    OA_CHECK(take_battle_camera(wheel, rig.height(), Rig::find_key, rig.sample()));
    expect_calls(rig.calls, 8);
    OA_CHECK(near(rig.camera.zoom, 1.15F));
    OA_CHECK(!(rig.camera.focus_dx == 0.0F && rig.camera.focus_dz == 0.0F));
    OA_CHECK(!rig.samples.empty());
    OA_CHECK(rig.samples.back().x == 100);
    OA_CHECK(rig.samples.back().y == 150);
    BattleIo down = rig.io(kind_wheel);
    down.notches = -1;
    OA_CHECK(matched_action(down) == "camera.zoom-out");
    BattleIo still = rig.io(kind_wheel);
    OA_CHECK(matched_action(still).empty());

    rig.camera.yaw_degrees = 5;
    BattleIo keep = rig.io(kind_key);
    keep.alt = true;
    keep.scancode = 21;
    keep.key = 13;
    OA_CHECK(matched_action(keep) == "camera.classic-view");
    OA_CHECK(!rig.take(keep));
    OA_CHECK(near(rig.camera.yaw_degrees, 5));
    OA_CHECK(rig.report.str().find("Keys binding keeps 13: SelectUnits.") != std::string::npos);
    BattleIo reset = rig.io(kind_key);
    reset.alt = true;
    reset.scancode = 21;
    reset.key = 'r';
    const auto marked = rig.samples.size();
    OA_CHECK(rig.take(reset));
    OA_CHECK(rig.samples.size() == marked);
    OA_CHECK(rig.camera.yaw_degrees == 0.0F);
    OA_CHECK(rig.report.str().find("Reset view: classic projection.") != std::string::npos);
    BattleIo letter = rig.io(kind_key);
    letter.scancode = 21;
    letter.key = 'r';
    rig.camera.yaw_degrees = 5;
    OA_CHECK(!rig.take(letter));
    OA_CHECK(near(rig.camera.yaw_degrees, 5));
    BattleIo unlock = rig.io(kind_key);
    unlock.alt = true;
    unlock.scancode = 24;
    unlock.key = 'u';
    OA_CHECK(matched_action(unlock) == "camera.unlocked");
    OA_CHECK(rig.take(unlock));
    OA_CHECK(rig.camera.unlocked);
    OA_CHECK(rig.take(unlock));
    OA_CHECK(!rig.camera.unlocked);

    rig.camera = {};
    rig.camera.unlocked = true;
    rig.orbiting = false;
    BattleIo drag = rig.io(kind_press);
    drag.alt = true;
    drag.x = 200;
    drag.y = 200;
    OA_CHECK(rig.take(drag));
    BattleIo far = rig.io(kind_move);
    far.x = 1000;
    far.y = 300;
    OA_CHECK(rig.take(far));
    OA_CHECK(near(rig.camera.yaw_degrees, -160));
    OA_CHECK(rig.camera.pitch_degrees > 21.0F);
    OA_CHECK(rig.camera.pitch_degrees < 22.0F);

    Rig denied{};
    denied.camera.yaw_degrees = 5;
    BattleIo blocked = denied.io(kind_press);
    blocked.alt = true;
    blocked.graphics = false;
    OA_CHECK(denied.take(blocked));
    OA_CHECK(near(denied.camera.yaw_degrees, 5));
    OA_CHECK(denied.told);
    OA_CHECK(denied.report.str().find(refused_message) != std::string::npos);
    const auto once = denied.report.str();
    OA_CHECK(denied.take(blocked));
    OA_CHECK(denied.report.str() == once);
    Rig quiet{};
    BattleIo silent = quiet.io(kind_press);
    silent.alt = true;
    silent.graphics = false;
    silent.report = nullptr;
    OA_CHECK(quiet.take(silent));
    OA_CHECK(!quiet.told);
    Rig classic_path{};
    BattleIo unlayered = classic_path.io(kind_press);
    unlayered.alt = true;
    unlayered.layered = false;
    OA_CHECK(!classic_path.take(unlayered));
    OA_CHECK(classic_path.camera.yaw_degrees == 0.0F);

    BattleIo centre = rig.io(kind_press);
    const auto view = view_centre(centre);
    OA_CHECK(view.width == 512);
    OA_CHECK(view.height == 432);
    OA_CHECK(near(view.centre_x, 256));
    OA_CHECK(near(view.centre_z, 216));
}

void player_layout_chords() {
    // A layout that keeps the orbit on Control and the right button, and zooms
    // in with the platform's primary key held.
    std::vector<live::ResolvedChord> layout(2);
    oa::ui::key_bindings::ChordError error{};
    layout[0].action = "pointer.camera-orbit";
    layout[0].chord = oa::ui::key_bindings::parse_chord("Ctrl+MouseRight", error).value();
    layout[0].parsed = true;
    layout[1].action = "camera.zoom-in";
    layout[1].chord = oa::ui::key_bindings::parse_chord("Primary+WheelUp", error).value();
    layout[1].parsed = true;

    Rig rig{};
    BattleIo press = rig.io(kind_press);
    press.control = true;
    press.right = true;
    OA_CHECK(matched_action(press).empty());
    press.chords = &layout;
    OA_CHECK(matched_action(press) == "pointer.camera-orbit");
    BattleIo stock = rig.io(kind_press);
    stock.alt = true;
    OA_CHECK(matched_action(stock) == "pointer.camera-orbit");
    stock.chords = &layout;
    OA_CHECK(matched_action(stock).empty());

    BattleIo wheel = rig.io(kind_wheel);
    wheel.notches = 1;
    wheel.chords = &layout;
    OA_CHECK(matched_action(wheel).empty());
    wheel.meta = true;
    wheel.platform.primary_is_meta = true;
    OA_CHECK(matched_action(wheel) == "camera.zoom-in");
    wheel.platform.primary_is_meta = false;
    OA_CHECK(matched_action(wheel).empty());

    // A layout that binds no camera action answers nothing.
    const std::vector<live::ResolvedChord> none;
    stock.chords = &none;
    OA_CHECK(matched_action(stock).empty());
}

void turned_pick_and_orders() {
    GroundLiveCamera classic{};
    PickWrite write{};
    int32_t point_x = -1;
    int32_t point_y = -1;
    int32_t point_z = -1;
    int16_t cell_x = -1;
    int16_t cell_z = -1;
    uint16_t hover = 7;
    uint32_t flags = live::flag_on_radar;
    write.point_x = &point_x;
    write.point_y = &point_y;
    write.point_z = &point_z;
    write.cell_x = &cell_x;
    write.cell_z = &cell_z;
    write.hover_feature = &hover;
    write.command_flags = &flags;
    write.inside = true;
    write.play_x2 = 511;
    write.play_y2 = 431;
    write.mouse_x = 256;
    write.mouse_y = 216;
    auto feature = [](Cell) { return static_cast<uint16_t>(42); };
    OA_CHECK(!pick_turned(classic, write, flat_height, feature));
    GroundLiveCamera camera{};
    camera.yaw_degrees = 10;
    camera.pitch_degrees = 4;
    write.radar = true;
    OA_CHECK(!pick_turned(camera, write, flat_height, feature));
    write.radar = false;
    write.inside = false;
    OA_CHECK(!pick_turned(camera, write, flat_height, feature));
    write.inside = true;
    write.point_x = nullptr;
    OA_CHECK(!pick_turned(camera, write, flat_height, feature));
    write.point_x = &point_x;
    write.point_y = nullptr;
    OA_CHECK(!pick_turned(camera, write, flat_height, feature));
    write.point_y = &point_y;
    write.point_z = nullptr;
    OA_CHECK(!pick_turned(camera, write, flat_height, feature));
    write.point_z = &point_z;
    int calls = 0;
    auto climbing = [&](int32_t, int32_t) { return calls++; };
    OA_CHECK(pick_turned(camera, write, climbing, feature));
    expect_calls(calls, 8);
    if (point_z != fixed_of_pixel(7))
        std::fprintf(stderr, "picked height %d\n", point_z);
    OA_CHECK(point_z == fixed_of_pixel(7));
    OA_CHECK(point_x != -1);
    OA_CHECK(point_y != -1);
    OA_CHECK(cell_x >= 8 && cell_x <= 24);
    OA_CHECK(cell_z >= 8 && cell_z <= 24);
    OA_CHECK(hover == 42);
    OA_CHECK((flags & live::flag_on_radar) == 0);
    OA_CHECK((flags & live::flag_on_field) != 0);
    OA_CHECK((flags & live::flag_active) != 0);
    alignas(4) unsigned char odd[8]{};
    odd[1] = static_cast<unsigned char>(live::flag_on_radar);
    odd[4] = 0x01;
    write.command_flags = reinterpret_cast<uint32_t*>(odd + 1);
    calls = 0;
    OA_CHECK(pick_turned(camera, write, climbing, feature));
    OA_CHECK(odd[1] == static_cast<unsigned char>(live::flag_on_field | live::flag_active));
    OA_CHECK(odd[2] == 0 && odd[3] == 0 && odd[4] == 0x01);
    write.command_flags = &flags;
    write.cell_x = nullptr;
    write.hover_feature = &hover;
    hover = 7;
    calls = 0;
    OA_CHECK(pick_turned(camera, write, climbing, feature));
    OA_CHECK(hover == 7);

    Matrix matrix{};
    OA_CHECK(battle_view_matrix(camera, 0, 0, 512, 432, flat_height, matrix));
    OA_CHECK(!battle_view_matrix(camera, 0, 0, 0, 432, flat_height, matrix));
    OA_CHECK(!battle_view_matrix(camera, 0, 0, 512, -1, flat_height, matrix));
    const int32_t pixel = 8 << 16;
    const Corner low{-pixel, 0, -pixel};
    const Corner high{pixel, 0, pixel};
    const int32_t pos_x = 256 << 16;
    const int32_t pos_y = 8 << 16;
    const int32_t pos_z = 220 << 16;
    OA_CHECK(
        footprint_hit(matrix, 0, 0, pos_x, pos_y, pos_z, 0, 0, 0, low, high, 256, 216, true, 0, 0)
    );
    OA_CHECK(
        !footprint_hit(matrix, 0, 0, pos_x, pos_y, pos_z, 0, 0, 0, low, high, 0, 0, true, 0, 0)
    );
    OA_CHECK(footprint_hit(
        matrix,
        0,
        0,
        pos_x,
        pos_y,
        pos_z,
        0,
        0,
        0,
        low,
        high,
        256,
        216,
        false,
        live::plot_obscured,
        live::script_hidden
    ));
    OA_CHECK(!footprint_hit(
        matrix,
        0,
        0,
        pos_x,
        pos_y,
        pos_z,
        0,
        0,
        0,
        low,
        high,
        256,
        216,
        true,
        live::plot_obscured,
        live::script_hidden
    ));
    OA_CHECK(footprint_hit(
        matrix,
        0,
        0,
        pos_x,
        pos_y,
        pos_z,
        0,
        0,
        0,
        low,
        high,
        256,
        216,
        true,
        live::plot_obscured,
        0
    ));
    OA_CHECK(footprint_hit(
        matrix,
        0,
        0,
        pos_x,
        pos_y,
        pos_z,
        0,
        0,
        0,
        low,
        high,
        256,
        216,
        true,
        0,
        live::script_hidden
    ));
    OA_CHECK(footprint_hit_battle(
        camera,
        0,
        0,
        512,
        432,
        pos_x,
        pos_y,
        pos_z,
        0,
        0,
        0,
        low,
        high,
        256,
        216,
        true,
        0,
        0,
        flat_height
    ));
    OA_CHECK(!footprint_hit_battle(
        camera,
        0,
        0,
        0,
        432,
        pos_x,
        pos_y,
        pos_z,
        0,
        0,
        0,
        low,
        high,
        256,
        216,
        true,
        0,
        0,
        flat_height
    ));
    // The view's own centre supplies the height. Swapping the axes samples another cell.
    auto ridge = [](int32_t x, int32_t z) { return x == 256 && z == 248 ? 0 : 180; };
    Matrix along{};
    Matrix across{};
    OA_CHECK(battle_view_matrix(camera, 0, 32, 512, 432, ridge, along));
    OA_CHECK(battle_view_matrix(camera, 32, 0, 512, 432, ridge, across));
    OA_CHECK(along != across);
    bool separated = false;
    for (int32_t y = 140; y < 300 && !separated; y += 2) {
        for (int32_t x = 180; x < 340 && !separated; x += 2) {
            const bool on_view = footprint_hit(
                along, 0, 32, pos_x, pos_y, pos_z, 0, 0, 0, low, high, x, y, true, 0, 0
            );
            const bool on_swap = footprint_hit(
                across, 0, 32, pos_x, pos_y, pos_z, 0, 0, 0, low, high, x, y, true, 0, 0
            );
            if (on_view == on_swap)
                continue;
            separated = true;
            OA_CHECK(
                footprint_hit_battle(
                    camera,
                    0,
                    32,
                    512,
                    432,
                    pos_x,
                    pos_y,
                    pos_z,
                    0,
                    0,
                    0,
                    low,
                    high,
                    x,
                    y,
                    true,
                    0,
                    0,
                    ridge
                ) == on_view
            );
        }
    }
    OA_CHECK(separated);

    int32_t radar_x = -1;
    int32_t radar_y = -1;
    int32_t radar_w = -1;
    int32_t radar_h = -1;
    OA_CHECK(!turn_radar(
        classic,
        0,
        0,
        512,
        432,
        2048,
        2048,
        4,
        4,
        0,
        0,
        0,
        0,
        &radar_x,
        &radar_y,
        &radar_w,
        &radar_h,
        flat_height
    ));
    OA_CHECK(!turn_radar(
        camera,
        0,
        0,
        512,
        432,
        2048,
        2048,
        4,
        4,
        0,
        0,
        0,
        0,
        nullptr,
        &radar_y,
        &radar_w,
        &radar_h,
        flat_height
    ));
    radar_x = 3;
    radar_y = 5;
    radar_w = 7;
    radar_h = 9;
    OA_CHECK(!turn_radar(
        camera,
        0,
        0,
        512,
        432,
        2048,
        2048,
        4,
        4,
        0,
        0,
        0,
        0,
        &radar_x,
        nullptr,
        &radar_w,
        &radar_h,
        flat_height
    ));
    OA_CHECK(radar_x == 3 && radar_y == 5 && radar_w == 7 && radar_h == 9);
    OA_CHECK(turn_radar(
        camera,
        0,
        0,
        512,
        432,
        2048,
        2048,
        4,
        4,
        0,
        0,
        0,
        0,
        &radar_x,
        &radar_y,
        &radar_w,
        &radar_h,
        flat_height
    ));
    OA_CHECK(radar_x != -1);
    OA_CHECK(radar_w != 0);

    int32_t out_x = 0;
    int32_t out_y = 0;
    OA_CHECK(!turned_edge(classic, 10, 20, 26, 20, 512, 432, out_x, out_y, flat_height));
    OA_CHECK(!turned_edge(camera, 10, 20, 10, 20, 512, 432, out_x, out_y, flat_height));
    OA_CHECK(turned_edge(camera, 10, 20, 26, 20, 512, 432, out_x, out_y, flat_height));
    OA_CHECK(out_x != 10 || out_y != 20);

    const auto shown = screen_unit(4, pos_x, pos_y, pos_z, live::unit_alive, 3);
    OA_CHECK(shown.alive);
    OA_CHECK(shown.slot == 4);
    std::ostringstream slots;
    OA_CHECK(
        report_unit_screens(
            classic, 0, 0, 512, 432, 0, 0, &slots, 0, 4, [&](int) { return shown; }, flat_height
        ) == 0
    );
    OA_CHECK(
        report_unit_screens(
            camera, 0, 0, 512, 432, 0, 0, nullptr, 0, 4, [&](int) { return shown; }, flat_height
        ) == 0
    );
    OA_CHECK(
        report_unit_screens(
            camera, 0, 0, 512, 432, 0, 0, &slots, 5, 4, [&](int) { return shown; }, flat_height
        ) == 0
    );
    const auto dead = screen_unit(4, pos_x, pos_y, pos_z, 0, 3);
    OA_CHECK(
        report_unit_screens(
            camera, 0, 0, 512, 432, 0, 0, &slots, 4, 4, [&](int) { return dead; }, flat_height
        ) == 0
    );
    OA_CHECK(slots.str().empty());
    OA_CHECK(
        report_unit_screens(
            camera,
            0,
            0,
            512,
            432,
            0,
            0,
            &slots,
            4,
            4,
            [&](int slot) { return screen_unit(slot, pos_x, pos_y, pos_z, live::unit_alive, 1); },
            flat_height
        ) == 1
    );
    OA_CHECK(slots.str().find("Slot 4 screen") != std::string::npos);
    std::ostringstream many;
    const int printed = report_unit_screens(
        camera,
        0,
        0,
        512,
        432,
        0,
        0,
        &many,
        0,
        12,
        [&](int slot) { return screen_unit(slot, pos_x, pos_y, pos_z, live::unit_alive, 1); },
        flat_height
    );
    OA_CHECK(printed == 12);
    OA_CHECK(many.str().find("Slot 11 screen") != std::string::npos);
    OA_CHECK(many.str().find("Slot 12 screen") == std::string::npos);

    write_order_cell(3 << 20, 5 << 20, nullptr);
    std::ostringstream order;
    write_order_cell(3 << 20, 5 << 20, &order);
    OA_CHECK(order.str() == "Order target cell 3,5\n");
}

struct Made {
    int kind{};
    int32_t x{};
    int32_t y{};
    int32_t key{};
    uint16_t scancode{};
    bool system{};
    bool shift{};
    bool primary{};
    bool right{};
    bool middle{};
    bool finger{};
    bool released{};
    bool double_click{};
    bool repeat{};
    float notches{};
};

Made accept(HeadlessIn in, std::array<uint8_t, 512>& held) {
    const HeadlessOut out = map_headless(in, held);
    Made made{};
    const bool stored = store_headless(out, made);
    OA_CHECK(stored == out.accepted);
    return made;
}

void headless_events_rest() {
    std::array<uint8_t, 512> held{};
    HeadlessIn key{};
    key.kind = live::input_key_down;
    const HeadlessOut missing = map_headless(key, held);
    OA_CHECK(missing.failed);
    OA_CHECK(missing.problem != nullptr);
    Made ignored{};
    OA_CHECK(!store_headless(missing, ignored));
    key.keycode = 114;
    key.scancode = 21;
    Made made = accept(key, held);
    OA_CHECK(made.kind == kind_key);
    OA_CHECK(made.key == 114);
    OA_CHECK(!made.repeat);
    OA_CHECK(held[21] == 1);
    // Down again with no release between is the held key's repeat.
    made = accept(key, held);
    OA_CHECK(made.kind == kind_key && made.repeat);
    key.kind = live::input_key_up;
    made = accept(key, held);
    OA_CHECK(!made.repeat);
    OA_CHECK(made.kind == live::kind_key_up);
    OA_CHECK(held[21] == 0);
    key.kind = live::input_key_down;
    key.scancode = 512;
    key.keycode = 1;
    made = accept(key, held);
    OA_CHECK(made.scancode == 512);
    key.scancode = live::scancode_left_alt;
    key.keycode = 1073742050;
    accept(key, held);
    HeadlessIn wheel{};
    wheel.kind = live::input_wheel;
    wheel.wheel_y = -2;
    wheel.x = 4;
    wheel.y = 5;
    made = accept(wheel, held);
    OA_CHECK(made.kind == kind_wheel);
    OA_CHECK(near(made.notches, -2));
    OA_CHECK(made.system);
    HeadlessIn pad{};
    pad.kind = live::input_pad_down;
    pad.keycode = 6;
    made = accept(pad, held);
    OA_CHECK(made.kind == kind_pad);
    OA_CHECK(made.key == 6);
    OA_CHECK(!made.released);
    pad.kind = live::input_pad_up;
    made = accept(pad, held);
    OA_CHECK(made.kind == kind_pad);
    OA_CHECK(made.key == 6);
    OA_CHECK(made.released);
    HeadlessIn finger{};
    finger.kind = live::input_finger_down;
    made = accept(finger, held);
    OA_CHECK(made.kind == kind_press);
    OA_CHECK(made.finger);
    finger.kind = live::input_finger_up;
    made = accept(finger, held);
    OA_CHECK(made.kind == kind_release);
    OA_CHECK(made.finger);
    finger.kind = live::input_finger_move;
    made = accept(finger, held);
    OA_CHECK(made.kind == kind_move);
    OA_CHECK(made.finger);
    finger.kind = live::input_pointer_move;
    made = accept(finger, held);
    OA_CHECK(made.kind == kind_move);
    OA_CHECK(!made.finger);
    HeadlessIn button{};
    button.kind = live::input_button_down;
    button.button = live::button_right;
    button.clicks = 2;
    made = accept(button, held);
    OA_CHECK(made.right);
    OA_CHECK(made.double_click);
    button.button = live::button_middle;
    button.clicks = 1;
    made = accept(button, held);
    OA_CHECK(made.middle);
    OA_CHECK(!made.double_click);
    button.button = live::button_left;
    OA_CHECK(accept(button, held).kind == kind_press);
    // A press in the input file has no point. It keeps the move that came before it.
    Made kept{};
    kept.x = 320;
    kept.y = 300;
    HeadlessIn bare_press{};
    bare_press.kind = live::input_button_down;
    bare_press.button = live::button_left;
    OA_CHECK(store_headless(map_headless(bare_press, held), kept));
    OA_CHECK(kept.x == 320);
    OA_CHECK(kept.y == 300);
    bare_press.has_point = true;
    bare_press.x = 199;
    bare_press.y = 138;
    OA_CHECK(store_headless(map_headless(bare_press, held), kept));
    OA_CHECK(kept.x == 199);
    OA_CHECK(kept.y == 138);
    button.kind = live::input_button_up;
    OA_CHECK(accept(button, held).kind == kind_release);
    button.button = 9;
    const HeadlessOut unknown = map_headless(button, held);
    OA_CHECK(!unknown.accepted);
    HeadlessIn text{};
    text.kind = live::input_text;
    OA_CHECK(!map_headless(text, held).accepted);
    held[live::scancode_left_shift] = 1;
    held[live::scancode_left_ctrl] = 1;
    wheel.kind = live::input_wheel;
    made = accept(wheel, held);
    OA_CHECK(made.shift);
    OA_CHECK(made.primary);
    held[live::scancode_left_shift] = 0;
    held[live::scancode_right_shift] = 1;
    held[live::scancode_left_ctrl] = 0;
    held[live::scancode_right_gui] = 1;
    made = accept(wheel, held);
    OA_CHECK(made.shift);
    OA_CHECK(made.primary);
}

} // namespace

int main() {
    picture_actions_and_projection();
    small_helpers();
    shell_choice();
    pose_lines_and_refusal();
    shared_chords_and_battle_input();
    player_layout_chords();
    turned_pick_and_orders();
    headless_events_rest();
    return oa::test::check_exit_status();
}
