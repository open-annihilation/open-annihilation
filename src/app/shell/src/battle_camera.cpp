// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle camera: the view's place and its limits, the scroll, the zoom,
// the middle-click pan and the turned view's drags. Which button does what
// is in battle_camera_roles.cpp.
#include "oa/app/shell/battle_camera.hpp"

#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/camera_inversion.hpp"
#include "oa/app/shell/camera_view.hpp"
#include "oa/app/shell/camera_zoom.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/present/live_camera/edge_scroll.hpp"
#include "oa/present/live_camera/scene_grid.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace oa::app {

namespace live = renderer_live_camera;
namespace keys = ui::key_bindings;
namespace choices = ui::engine_settings;
using oa::base::game_math::signed_high_word;

namespace {

/// The longest step the zoom eases by, in seconds, however long since the
/// last frame, and the step a battle's first frame takes.
constexpr float kLongestZoomStep = 0.05F;
constexpr float kFirstZoomStep = 1.0F / 120.0F;

/// How near the target's logarithm the eased zoom's must come for the zoom
/// to take the target: a ten-thousandth of the zoom.
constexpr double kZoomArrival = 1.0e-4;

/// Stay below a tenth of the remaining distance even on a late frame.
constexpr double kOverviewStep = 0.095;
/// At the largest map size this leaves less than half a screen pixel.
constexpr double kOverviewArrival = 0.00001;

/// The farthest the view's exact place goes from the map's corner, in map
/// pixels, whatever moves it: far past any map, and well within a camera's
/// whole map pixels.
constexpr double kFarthestViewPlace = 16'777'216.0;

/// The wheel steps short of an end of the zoom's range that count as at it,
/// well above the rounding of a target to float and below any step a
/// trackpad sends.
constexpr double kZoomWheelEndSlack = 1.0e-4;

constexpr double kNanosecondsPerSecond = 1.0e9;

/// A map pixel in the 16 fraction bits points are given in.
constexpr float kPointScale = 65536.0F;

/// How far up the picture a map pixel of height lifts a point, in map pixels.
constexpr float kHeightLift = 0.5F;

/// How far from the battlefield's middle the last picture may show the view's
/// middle, in whole frame pixels rounded from it, and still show it there.
constexpr float kSameMiddle = 0.5F;

/// How often the turned pick reads the ground's height again.
constexpr int kPickPasses = 6;

/// How often a turned view is moved inside the limits before its middle is
/// taken as it lies: each move brings other ground there.
constexpr int kMiddlePasses = 16;

/// How near the limits, in map pixels, the ground the picture drew in the
/// view's middle is asked for: it lies that near the ground stepped to.
constexpr double kDrawnReach = 64.0;

static_assert(
    choices::closest_zoom(choices::ZoomInLimit::four_times) == kMaxBattlefieldZoom,
    "Maximum zoom in's closest choice is the closest any view zooms in"
);

/// Two places are the same to the view when they are under a map pixel apart.
bool same_place(double one, double other) noexcept {
    return std::abs(one - other) < 1.0;
}

/// A ground point in map pixels: its column, its height and its row.
std::array<double, 3> ground_pixels(const GroundPoint& ground) noexcept {
    const auto pixels = [](int32_t point) {
        return static_cast<double>(point) / static_cast<double>(kPointScale);
    };
    return {pixels(ground.x), pixels(ground.y), pixels(ground.z)};
}

/// The number that ends an action id, 1 to 4, or 0 when the id is another.
int saved_view_number(std::string_view id, std::string_view stem) noexcept {
    if (id.size() != stem.size() + 1 || !id.starts_with(stem))
        return 0;
    const int number = id.back() - '0';
    return number >= 1 && number <= 4 ? number : 0;
}

} // namespace

/// The battlefield's rectangle, the map's size and what the zoom shows of it.
struct BattleCamera::Viewport {
    CameraArea area{};
    std::array<int32_t, 2> map{};
    double zoom{1.0};
    double visible_x{}; ///< map pixels across the battlefield
    double visible_z{}; ///< map pixels down it

    [[nodiscard]] bool loaded() const noexcept { return map[0] > 0 && map[1] > 0; }

    [[nodiscard]] bool contains(float x, float y) const noexcept {
        return x >= static_cast<float>(area.left) && y >= static_cast<float>(area.top) &&
               x < static_cast<float>(area.left + area.width) &&
               y < static_cast<float>(area.top + area.height);
    }

    [[nodiscard]] float centre_x() const noexcept {
        return static_cast<float>(area.left) + static_cast<float>(area.width) / 2.0F;
    }

    [[nodiscard]] float centre_y() const noexcept {
        return static_cast<float>(area.top) + static_cast<float>(area.height) / 2.0F;
    }
};

BattleCamera::BattleCamera(const CameraAdapter& adapter)
    : adapter_(adapter), state_(std::make_unique<State>()) {
    if (adapter.play_area == nullptr || adapter.shown_map == nullptr ||
        adapter.height_at == nullptr || adapter.scroll_distance == nullptr ||
        adapter.start_view == nullptr)
        throw std::invalid_argument("the battle camera's adapter lacks a required member");
    if ((adapter.store_view == nullptr) != (adapter.recall_view == nullptr))
        throw std::invalid_argument("the battle camera's adapter stores views it cannot recall");
}

BattleCamera::~BattleCamera() = default;

BattleCamera::State& BattleCamera::state() {
    return *state_;
}

const BattleCamera::State& BattleCamera::state() const {
    return *state_;
}

// What the adapter answers.

BattleCamera::Viewport BattleCamera::viewport() const {
    Viewport shown;
    shown.area = adapter_.play_area(adapter_.context);
    shown.map = adapter_.shown_map(adapter_.context);
    shown.zoom = static_cast<double>(state_->zoom <= 0.0F ? 1.0F : state_->zoom);
    shown.visible_x = static_cast<double>(shown.area.width) / shown.zoom;
    shown.visible_z = static_cast<double>(shown.area.height) / shown.zoom;
    return shown;
}

bool BattleCamera::held() const {
    return adapter_.view_held != nullptr && adapter_.view_held(adapter_.context);
}

bool BattleCamera::scripted() const {
    return adapter_.scripted != nullptr && adapter_.scripted(adapter_.context);
}

std::optional<GroundPoint> BattleCamera::followed() const {
    if (adapter_.followed_point == nullptr)
        return std::nullopt;
    return adapter_.followed_point(adapter_.context);
}

void BattleCamera::end_follow() {
    if (adapter_.follow_stopped != nullptr)
        adapter_.follow_stopped(adapter_.context);
}

void BattleCamera::tell_placed(uint32_t flags, bool followed) {
    if (adapter_.view_placed == nullptr)
        return;
    const auto drawn = view_camera();
    adapter_.view_placed(adapter_.context, {drawn[0], drawn[1], flags, followed});
}

bool BattleCamera::shows_turn() const {
    return state_->settings.allow_full_3d && state_->renderer.turned_drawable && turned();
}

// What the host tells.

void BattleCamera::configure(const choices::EngineSettings& settings) {
    const State::Settings before = state_->settings;
    State::Settings& now = state_->settings;
    now.edge_scroll = settings.edge_scroll;
    now.middle_click_pan = settings.middle_click_pan;
    now.wheel_zoom = settings.wheel_zoom;
    now.allow_full_3d = settings.allow_full_3d;
    now.unlocked_camera = settings.unlocked_camera;
    now.invert_pan = settings.invert_3d_camera_pan;
    now.invert_rotation = settings.invert_3d_camera_rotation;
    now.invert_zoom = settings.invert_mouse_zoom;
    now.left_click_orders = settings.left_click_orders;
    now.max_zoom_in = settings.max_zoom_in;
    now.max_zoom_out = settings.max_zoom_out;
    now.past_map_edge = settings.view_past_map_edge;

    // Turning Full 3D off leaves the place where the turn had it.
    if (before.allow_full_3d && !now.allow_full_3d)
        classic_pose();
    else if (before.unlocked_camera != now.unlocked_camera)
        live::set_unlocked(state_->pose, now.unlocked_camera);
    // Turning the wheel zoom off brings the battlefield back to its own scale.
    if (before.wheel_zoom && !now.wheel_zoom) {
        ease_zoom_to(kDefaultBattlefieldZoom);
    } else if (before.max_zoom_out != now.max_zoom_out || before.max_zoom_in != now.max_zoom_in) {
        // A view past the zoom's new limits comes back within them about the
        // battlefield's centre, from the next frame.
        const auto [least, most] = zoom_limits();
        const float target = std::clamp(state_->zoom_target, least, most);
        if (target != state_->zoom_target || state_->zoom < least || state_->zoom > most)
            ease_zoom_to(target);
    }
    // A view past the new limits of View past the map's edge is held within
    // them from the next frame, not from where it lies now.
    if (before.past_map_edge != now.past_map_edge)
        state_->view_hold = {};
    // Turning middle-click panning off stops a pan that is already running.
    if (before.middle_click_pan && !now.middle_click_pan)
        end_middle_pan();
}

void BattleCamera::use_renderer(const CameraRenderer& renderer) {
    state_->renderer = renderer;
    if (!renderer.turned_drawable)
        end_drag();
}

void BattleCamera::start_battle() {
    state_->zoom = kDefaultBattlefieldZoom;
    state_->zoom_target = kDefaultBattlefieldZoom;
    state_->zoom_focus = {};
    state_->zoom_wheel = {};
    state_->minimap_target.reset();
    state_->zoom_clock_valid = false;
    state_->exact_view = {};
    state_->view_hold = {};
    state_->saved = {};
    reset_pose();
    if (const auto start = adapter_.start_view(adapter_.context))
        set_position((*start)[0], (*start)[1], 0);
}

void BattleCamera::reset_pose() {
    classic_pose();
    state_->view = {};
    state_->projection = {};
    state_->drawn = false;
    state_->orbiting = false;
    state_->classic_kept = false;
}

void BattleCamera::note_drawn(const live::View& view, const live::Matrix& projection) {
    state_->view = view;
    state_->projection = projection;
    state_->drawn = true;
}

// The place and its limits.

double BattleCamera::edge_share() const {
    return choices::past_map_edge_share(state_->settings.past_map_edge);
}

std::optional<double> BattleCamera::hold_from(double centre) const {
    // Only a zoom at 50% leaves a view past the limits on purpose; at 25%
    // and Off a view past them was held for a smaller battlefield, and the
    // limits alone bring it back.
    if (!state_->view_hold.held ||
        edge_share() != choices::past_map_edge_share(choices::ViewPastMapEdge::one_half))
        return std::nullopt;
    return centre;
}

std::array<double, 2> BattleCamera::view_place() const {
    const State::ExactView& exact = state_->exact_view;
    if (exact.held && exact.camera_x == state_->camera_x && exact.camera_z == state_->camera_z)
        return {exact.x, exact.z};
    return {static_cast<double>(state_->camera_x), static_cast<double>(state_->camera_z)};
}

std::array<int32_t, 2> BattleCamera::limited_camera() const {
    const Viewport shown = viewport();
    if (!shown.loaded())
        return {state_->camera_x, state_->camera_z};
    const double share = edge_share();
    const State::ExactView& exact = state_->exact_view;
    // A camera taken from the view's exact place, which may lie up to a
    // screen pixel and a map pixel from it zoomed out, is held already
    // where the limits hold that place.
    const bool taken =
        exact.held && exact.camera_x == state_->camera_x && exact.camera_z == state_->camera_z;
    const auto along =
        [&](int32_t camera, double place, double visible, int32_t map, double centre) {
            const auto from = hold_from(centre);
            const auto size = static_cast<double>(map);
            if (taken && same_place(held_view(place, visible, size, share, from), place))
                return camera;
            return held_camera(camera, visible, size, share, from);
        };
    return {
        along(state_->camera_x, exact.x, shown.visible_x, shown.map[0], state_->view_hold.centre_x),
        along(state_->camera_z, exact.z, shown.visible_z, shown.map[1], state_->view_hold.centre_z)
    };
}

std::array<int32_t, 2> BattleCamera::shake() const {
    if (adapter_.shake_offset == nullptr)
        return {};
    return adapter_.shake_offset(adapter_.context);
}

std::array<int32_t, 2> BattleCamera::view_camera() const {
    const auto camera = limited_camera();
    const auto shaken = shake();
    return {camera[0] + shaken[0], camera[1] + shaken[1]};
}

bool BattleCamera::draws_exact_view() const {
    const State::ExactView& exact = state_->exact_view;
    if (!state_->between_pixels || !exact.held)
        return false;
    const auto camera = limited_camera();
    return camera[0] == state_->camera_x && camera[1] == state_->camera_z &&
           camera[0] == exact.camera_x && camera[1] == exact.camera_z;
}

std::array<double, 2> BattleCamera::view_offset() const {
    if (!draws_exact_view())
        return {};
    const State::ExactView& exact = state_->exact_view;
    return {
        std::clamp(exact.drawn_x - static_cast<double>(exact.camera_x), 0.0, 1.0),
        std::clamp(exact.drawn_z - static_cast<double>(exact.camera_z), 0.0, 1.0)
    };
}

std::array<double, 2> BattleCamera::view_shift() const {
    // The picture moves from the same view, on the same terms, as its
    // offset is drawn from.
    if (!state_->moved_by_card || !draws_exact_view())
        return {};
    const State::ExactView& exact = state_->exact_view;
    const auto scale = static_cast<double>(state_->zoom > 0.0F ? state_->zoom : 1.0F);
    // The point drawn at the battlefield's corner lands that far from it,
    // within half a screen pixel, held there against a rounding beyond it.
    const auto rest = [scale](double drawn, double place) {
        return std::clamp((drawn - place) * scale, -0.5, 0.5);
    };
    return {rest(exact.drawn_x, exact.x), rest(exact.drawn_z, exact.z)};
}

std::array<double, 2> BattleCamera::settle(bool between, bool on_grid, bool moved_by_card) {
    // A view whose camera was taken by another rule takes it again from
    // its exact place.
    on_grid = between && on_grid;
    state_->moved_by_card = on_grid && moved_by_card;
    const bool changed = between != state_->between_pixels || on_grid != state_->on_scene_grid;
    state_->between_pixels = between;
    state_->on_scene_grid = on_grid;
    const State::ExactView& exact = state_->exact_view;
    if (changed && exact.held && exact.camera_x == state_->camera_x &&
        exact.camera_z == state_->camera_z)
        put_exact(exact.x, exact.z);
    return view_offset();
}

void BattleCamera::put_exact(double x, double z) {
    // A held picture keeps the camera where it was copied.
    if (held())
        return;
    state_->minimap_target.reset();
    x = std::clamp(x, -kFarthestViewPlace, kFarthestViewPlace);
    z = std::clamp(z, -kFarthestViewPlace, kFarthestViewPlace);
    // A view drawn between map pixels is drawn at the screen pixel nearest
    // its place, counted from the map's corner, and lies past its camera's
    // map pixel; one drawn on whole map pixels is drawn at the nearest.
    const uint32_t step = present::scene_step(state_->zoom);
    const auto camera = [&](double place) {
        if (!state_->between_pixels)
            return std::pair{static_cast<int32_t>(std::round(place)), place};
        if (!state_->on_scene_grid)
            return std::pair{static_cast<int32_t>(std::floor(place)), place};
        const auto origin = present::scene_origin(place, step);
        return std::pair{
            static_cast<int32_t>(origin.map_pixel),
            static_cast<double>(origin.map_pixel) +
                static_cast<double>(origin.phase) / static_cast<double>(step)
        };
    };
    const auto [camera_x, drawn_x] = camera(x);
    const auto [camera_z, drawn_z] = camera(z);
    state_->exact_view = {true, x, z, camera_x, camera_z, drawn_x, drawn_z};
    state_->camera_x = camera_x;
    state_->camera_z = camera_z;
    state_->camera_moved = true;
    tell_placed(0, false);
}

void BattleCamera::place_as_given(double x, double z) {
    put_exact(x, z);
}

void BattleCamera::remember_view(double x, double z) {
    const Viewport shown = viewport();
    state_->view_hold = {true, x + shown.visible_x / 2.0, z + shown.visible_z / 2.0};
}

std::optional<std::array<double, 2>> BattleCamera::within_limits(double x, double z) const {
    const Viewport shown = viewport();
    if (!shown.loaded() || !(shown.visible_x > 0.0) || !(shown.visible_z > 0.0))
        return std::nullopt;
    const double share = edge_share();
    return std::array<double, 2>{
        held_view(x, shown.visible_x, static_cast<double>(shown.map[0]), share, std::nullopt),
        held_view(z, shown.visible_z, static_cast<double>(shown.map[1]), share, std::nullopt)
    };
}

std::optional<std::array<double, 2>> BattleCamera::within_turned_limits(double x, double z) const {
    const auto limited = within_limits(x, z);
    if (!limited || !shows_turn())
        return limited;
    const Viewport shown = viewport();
    const double half_pixel = 0.5 / shown.zoom;
    std::array<double, 2> place = *limited;
    for (int pass = 0; pass < kMiddlePasses; ++pass) {
        const live::View view = undrawn_view(place);
        live::Matrix matrix{};
        if (!live::projection(state_->pose, view, matrix))
            break;
        const auto ground =
            step_to_ground(matrix, shown.centre_x(), shown.centre_y(), view.focus_y, true);
        if (!ground)
            break;
        const auto classic = classic_place(ground_pixels(*ground));
        const auto kept = within_limits(classic[0], classic[1]);
        if (!kept)
            break;
        const double off_x = (*kept)[0] - classic[0];
        const double off_z = (*kept)[1] - classic[1];
        if (std::abs(off_x) < half_pixel && std::abs(off_z) < half_pixel)
            break;
        place = {place[0] + off_x, place[1] + off_z};
    }
    return place;
}

std::array<double, 2> BattleCamera::settled_turn(const std::array<double, 2>& from) {
    bool by_picture = false;
    const auto to = settled_place(from, by_picture);
    if (to == from)
        return from;
    State::Settling& last = state_->settling;
    const live::State& pose = state_->pose;
    const double move = std::hypot(to[0] - from[0], to[1] - from[1]);
    const double share = edge_share();
    const CameraArea area = viewport().area;
    const std::array<int32_t, 2> field{area.width, area.height};
    const bool rests = last.held && last.x == from[0] && last.z == from[1] &&
                       last.zoom == state_->zoom && last.pose.yaw_degrees == pose.yaw_degrees &&
                       last.pose.pitch_degrees == pose.pitch_degrees && last.share == share &&
                       last.field == field;
    // Rough ground can show other ground in the middle after every move. The
    // picture has the last word over the heights, and either only comes nearer.
    if (rests && (last.drawn != by_picture ? last.drawn : move > last.move / 2.0))
        return from;
    last = {true, by_picture, to[0], to[1], move, state_->zoom, pose, share, field};
    return to;
}

std::array<double, 2>
BattleCamera::settled_place(const std::array<double, 2>& from, bool& by_picture) const {
    auto stepped = within_turned_limits(from[0], from[1]).value_or(from);
    // A camera on a whole map pixel is within the limits up to the next one.
    if (stepped == within_limits(from[0], from[1]) && same_place(stepped[0], from[0]) &&
        same_place(stepped[1], from[1]))
        stepped = from;
    const auto classic_at = [this](const GroundPoint& ground) {
        return classic_place(ground_pixels(ground));
    };
    const auto kept_at = [this](const std::array<double, 2>& place) {
        return within_limits(place[0], place[1]).value_or(place);
    };
    // The picture shows smoother ground than the heights stepped down, and
    // what stands before it. Only near the limits does that matter.
    const auto near_middle = middle_ground(false);
    if (!near_middle)
        return stepped;
    const auto near = classic_at(*near_middle);
    if (kept_at({near[0] - kDrawnReach, near[1] - kDrawnReach}) ==
            std::array{near[0] - kDrawnReach, near[1] - kDrawnReach} &&
        kept_at({near[0] + kDrawnReach, near[1] + kDrawnReach}) ==
            std::array{near[0] + kDrawnReach, near[1] + kDrawnReach})
        return stepped;
    const auto drawn = drawn_middle();
    if (!drawn)
        return stepped;
    by_picture = true;
    const auto classic = classic_at(*drawn);
    const auto kept = kept_at(classic);
    return {from[0] + kept[0] - classic[0], from[1] + kept[1] - classic[1]};
}

std::array<double, 2> BattleCamera::classic_place(const std::array<double, 3>& ground) const {
    const Viewport shown = viewport();
    const auto [x, height, z] = ground;
    return {
        x - shown.visible_x / 2.0,
        z - height * static_cast<double>(kHeightLift) - shown.visible_z / 2.0
    };
}

std::array<double, 2> BattleCamera::held_place(double x, double z) const {
    const Viewport shown = viewport();
    const auto from = view_place();
    const double share = edge_share();
    const auto along = [&](double to, double at, double visible, int32_t map, double centre) {
        if (to == at)
            return at;
        return held_view(to, visible, static_cast<double>(map), share, hold_from(centre));
    };
    return {
        along(x, from[0], shown.visible_x, shown.map[0], state_->view_hold.centre_x),
        along(z, from[1], shown.visible_z, shown.map[1], state_->view_hold.centre_z)
    };
}

std::array<double, 2> BattleCamera::held_turned_place(double x, double z) const {
    // A centre a wider view left past this zoom, seen up close, is a frame
    // the card will not draw. While the view is turned, the limits are the
    // classic view's at this zoom with nothing remembered past them, so a
    // zoom in pulls the centre back and a pan stops there. While the view is
    // classic, the pan role's drag reaches this hold too, and it keeps the
    // remembered centre, as a classic zoom does.
    if (shows_turn())
        return within_turned_limits(x, z).value_or(std::array<double, 2>{x, z});
    const Viewport shown = viewport();
    const double share = edge_share();
    const auto along = [&](double place, double visible, int32_t map, double centre) {
        return held_view(place, visible, static_cast<double>(map), share, hold_from(centre));
    };
    return {
        along(x, shown.visible_x, shown.map[0], state_->view_hold.centre_x),
        along(z, shown.visible_z, shown.map[1], state_->view_hold.centre_z)
    };
}

void BattleCamera::place(double x, double z) {
    if (held() || !viewport().loaded())
        return;
    const auto from = view_place();
    const auto to = held_place(x, z);
    if (to != from)
        put_exact(to[0], to[1]);
}

void BattleCamera::tell_view() {
    tell_placed(state_->camera_flags, followed().has_value());
}

void BattleCamera::put_camera(int32_t x, int32_t z, uint32_t flags, bool followed) {
    // A held picture keeps the camera.
    if (held())
        return;
    state_->minimap_target.reset();
    // A jump is held by the limits alone. The camera the frames take is the
    // whole map pixel held_camera keeps inside them, the same one a frame
    // draws when no earlier view widens the span.
    const Viewport shown = viewport();
    if (!shown.loaded() || !(shown.visible_x > 0.0) || !(shown.visible_z > 0.0)) {
        state_->camera_x = x;
        state_->camera_z = z;
    } else {
        const double share = edge_share();
        state_->camera_x =
            held_camera(x, shown.visible_x, static_cast<double>(shown.map[0]), share, std::nullopt);
        state_->camera_z =
            held_camera(z, shown.visible_z, static_cast<double>(shown.map[1]), share, std::nullopt);
        remember_view(static_cast<double>(state_->camera_x), static_cast<double>(state_->camera_z));
    }
    state_->camera_flags = flags;
    // A camera put in place shows its own map pixel.
    state_->exact_view.held = false;
    tell_placed(flags, followed);
}

void BattleCamera::set_position(int32_t x, int32_t z, uint32_t flags) {
    put_camera(x, z, flags, false);
}

void BattleCamera::move_from_minimap(int32_t x, int32_t z, uint32_t flags) {
    if (held())
        return;
    if (state_->settings.max_zoom_out != choices::ZoomOutLimit::whole_map ||
        state_->zoom != zoom_range()[0] || state_->zoom >= kDefaultBattlefieldZoom) {
        set_position(x, z, flags);
        return;
    }
    state_->camera_flags = flags;
    state_->minimap_target = std::array{x, z};
}

void BattleCamera::centre_on(int32_t x, int32_t z) {
    const Viewport shown = viewport();
    if (!state_->between_pixels) {
        set_position(
            signed_high_word(x) - visible_map_pixels(shown.area.width, state_->zoom) / 2,
            signed_high_word(z) - visible_map_pixels(shown.area.height, state_->zoom) / 2,
            0
        );
        return;
    }
    const auto put = [this](double place_x, double place_z) {
        if (const auto limited = within_limits(place_x, place_z)) {
            put_exact((*limited)[0], (*limited)[1]);
            remember_view((*limited)[0], (*limited)[1]);
            return;
        }
        put_exact(place_x, place_z);
    };
    if (!state_->on_scene_grid || state_->moved_by_card) {
        put(static_cast<double>(x) / present::scene_step_one - shown.visible_x / 2.0,
            static_cast<double>(z) / present::scene_step_one - shown.visible_z / 2.0);
        return;
    }
    // The scene pixel the point lies in, on the pixels laid from the map's
    // corner, at the battlefield's middle: the view's place is that pixel's
    // start, which put_exact keeps.
    const uint32_t step = present::scene_step(state_->zoom);
    const auto corner = [step](int32_t point, int32_t battlefield) {
        const int64_t pixel = present::scene_pixel_of(point, step);
        return static_cast<double>(pixel - battlefield / 2) *
               static_cast<double>(present::scene_step_one) / static_cast<double>(step);
    };
    put(corner(x, shown.area.width), corner(z, shown.area.height));
}

void BattleCamera::follow() {
    const auto point = followed();
    if (!point)
        return;
    const CameraArea area = adapter_.play_area(adapter_.context);
    put_camera(
        signed_high_word(point->x) - visible_map_pixels(area.width, state_->zoom) / 2,
        signed_high_word(point->z) - visible_map_pixels(area.height, state_->zoom) / 2,
        0,
        true
    );
}

// The scroll and the middle-click pan.

void BattleCamera::scroll_by(double dx, double dy) {
    if (held())
        return;
    const Viewport shown = viewport();
    if (!shown.loaded() || (dx == 0.0 && dy == 0.0))
        return;
    if (shows_turn()) {
        std::ignore = scroll_turned(dx, dy);
        return;
    }
    // Zoom keeps the on-screen rate constant; the view's exact place keeps
    // the map's rate exact rather than rounding it every frame.
    const auto from = view_place();
    // A scroll ends a follow even when the view is already at its limit.
    end_follow();
    place(from[0] + dx / shown.zoom, from[1] + dy / shown.zoom);
}

bool BattleCamera::scroll_turned(double dx, double dy) {
    if (state_->dragging)
        return true;
    const auto drawn = projection();
    float along_x{};
    float along_z{};
    if (!drawn ||
        !live::pan_delta(*drawn, static_cast<float>(dx), static_cast<float>(dy), along_x, along_z))
        return false;
    end_follow();
    const auto from = view_place();
    // The same limits as a classic scroll.
    const auto to = held_turned_place(
        from[0] + static_cast<double>(along_x), from[1] + static_cast<double>(along_z)
    );
    put_exact(to[0], to[1]);
    const auto now = view_place();
    remember_view(now[0], now[1]);
    return true;
}

int32_t CameraFrame::scroll_direction(bool negative, bool positive) noexcept {
    return base::geometry::camera_scroll_direction(negative, [positive] { return positive; });
}

bool BattleCamera::scroll(const CameraFrame& frame) {
    // Neither keys nor the pointer move a script's camera.
    if (!viewport().loaded() || scripted())
        return false;
    // The map pixels moved in a frame are what the frame's real time is
    // worth at the game's scroll speed, so a second of scrolling covers the
    // same ground at any frame rate.
    const uint64_t elapsed_ns = state_->scroll_clock != 0 && frame.time_ns > state_->scroll_clock
                                    ? frame.time_ns - state_->scroll_clock
                                    : 0;
    state_->scroll_clock = frame.time_ns;
    const double step = adapter_.scroll_distance(adapter_.context, elapsed_ns);
    // A middle-click pan scrolls on its own curve, and neither the screen's
    // edges nor a held pan action add to it.
    if (state_->middle_pan.phase != middle_pan::Phase::idle) {
        const auto share = middle_pan::scroll_share(
            state_->middle_pan.anchor_x,
            state_->middle_pan.anchor_y,
            frame.pointer_x,
            frame.pointer_y
        );
        if (share.x == 0.0F && share.y == 0.0F)
            return false;
        scroll_by(static_cast<double>(share.x) * step, static_cast<double>(share.y) * step);
        return true;
    }
    int32_t way_x = frame.pan_x;
    int32_t way_z = frame.pan_z;
    // The pointer on the screen's outermost pixels scrolls toward that edge,
    // and in a corner both ways, whatever panel lies under it.
    if (state_->settings.edge_scroll && frame.edge_point) {
        const auto way = present::live_camera::edge_scroll(
            static_cast<int32_t>(std::floor((*frame.edge_point)[0])),
            static_cast<int32_t>(std::floor((*frame.edge_point)[1])),
            frame.frame_width,
            frame.frame_height,
            frame.edge_depth
        );
        way_x = CameraFrame::scroll_direction(way_x < 0 || way.x < 0, way_x > 0 || way.x > 0);
        way_z = CameraFrame::scroll_direction(way_z < 0 || way.y < 0, way_z > 0 || way.y > 0);
    }
    if (way_x == 0 && way_z == 0)
        return false;
    scroll_by(std::clamp(way_x, -1, 1) * step, std::clamp(way_z, -1, 1) * step);
    return true;
}

bool BattleCamera::take_middle_pan(
    const keys::InputEvent* event, const CameraPointer& pointer, bool may_start
) {
    State& now = *state_;
    // The release of the press that ended the pan gives no order. A left
    // order is given when the button comes up.
    if (event != nullptr && event->kind == keys::InputKind::button && !event->down &&
        now.middle_pan_swallow_button != 0 && event->button == now.middle_pan_swallow_button) {
        now.middle_pan_swallow_button = 0;
        return true;
    }
    const bool idle = now.middle_pan.phase == middle_pan::Phase::idle;
    const uint8_t pan_button = role_button("pointer.pan");
    middle_pan::Gesture gesture = middle_pan::Gesture::other;
    if (event == nullptr) {
        if (!pointer.moved && !pointer.focus_lost)
            return false;
        if (pointer.moved)
            gesture = middle_pan::Gesture::move;
    } else if (event->kind == keys::InputKind::button) {
        const bool pans = event->button == pan_button;
        if (!event->down && !pans)
            return false;
        if (pans)
            gesture =
                event->down ? middle_pan::Gesture::middle_down : middle_pan::Gesture::middle_up;
    } else if (
        event->kind == keys::InputKind::pad || (event->kind == keys::InputKind::key && !event->down)
    ) {
        return false;
    }
    if (idle && gesture != middle_pan::Gesture::middle_down)
        return false;

    const auto result = middle_pan::apply(
        now.middle_pan, gesture, pointer.x, pointer.y, now.settings.middle_click_pan, may_start
    );
    now.middle_pan = result.state;
    if (event == nullptr) // A motion still hovers, and a lost focus is no press to take.
        return false;
    if (result.swallow && event->kind == keys::InputKind::button && event->down) {
        const bool starting =
            event->button == pan_button && result.state.phase != middle_pan::Phase::idle;
        if (!starting)
            now.middle_pan_swallow_button = event->button;
    }
    if (result.swallow && event->kind == keys::InputKind::key)
        now.middle_pan_drop_text = true;
    return result.swallow;
}

void BattleCamera::end_middle_pan() {
    state_->middle_pan = {};
    state_->middle_pan_swallow_button = 0;
}

bool BattleCamera::take_dropped_text() {
    return std::exchange(state_->middle_pan_drop_text, false);
}

// The zoom.

float BattleCamera::zoom() const {
    return state_->zoom;
}

std::array<float, 2> BattleCamera::zoom_limits() const {
    const Viewport shown = viewport();
    return {
        least_battlefield_zoom(
            state_->settings.max_zoom_out,
            state_->renderer.furthest_zoom,
            shown.map[0],
            shown.map[1],
            shown.area.width,
            shown.area.height
        ),
        choices::closest_zoom(state_->settings.max_zoom_in)
    };
}

std::array<float, 2> BattleCamera::zoom_range() const {
    if (adapter_.zoom_range != nullptr) {
        if (const auto offered = adapter_.zoom_range(adapter_.context))
            return *offered;
    }
    return zoom_limits();
}

void BattleCamera::focus_on_centre() {
    const Viewport shown = viewport();
    state_->zoom_focus = {false, shown.centre_x(), shown.centre_y()};
}

void BattleCamera::ease_zoom_to(float zoom) {
    if (!viewport().loaded())
        return;
    // The point at the battlefield's centre stays there while the zoom
    // eases; a followed point, which the follow keeps there, goes on being
    // followed.
    focus_on_centre();
    const auto [least, most] = zoom_range();
    state_->zoom_target = std::clamp(zoom, least, most);
}

float BattleCamera::step_target(float steps) {
    // A target something else set since the wheel's last step begins the
    // count again.
    const auto [least, most] = zoom_range();
    State::ZoomWheel& wheel = state_->zoom_wheel;
    if (wheel.target != state_->zoom_target)
        wheel = {std::clamp(state_->zoom_target, least, most), 0.0, state_->zoom_target};
    const auto from = static_cast<double>(wheel.from);
    const auto factor = static_cast<double>(live::zoom_wheel_factor);
    // The steps in all, so that as many back return the target exactly. A
    // step toward an end counts in whole, though the target stops at the
    // end, but no further than the first whole step at or past it, and a
    // step toward an end the steps are already at counts nothing: the
    // first step back leaves the end, and as many back as reached it
    // return the target.
    const double way = steps > 0.0F ? 1.0 : -1.0;
    const double end =
        std::log(static_cast<double>(steps > 0.0F ? most : least) / from) / std::log(factor);
    const double short_of_end = way * (end - wheel.steps);
    if (short_of_end > kZoomWheelEndSlack) {
        const double counted = std::min(
            std::abs(static_cast<double>(steps)), std::ceil(short_of_end - kZoomWheelEndSlack)
        );
        wheel.steps += way * counted;
    }
    wheel.target =
        std::clamp(static_cast<float>(from * std::pow(factor, wheel.steps)), least, most);
    return wheel.target;
}

void BattleCamera::zoom_by_steps(float steps) {
    if (viewport().loaded())
        ease_zoom_to(step_target(steps));
}

void BattleCamera::zoom_by_steps(float steps, float x, float y, bool follow_pointer) {
    const Viewport shown = viewport();
    if (held() || steps == 0.0F || !shown.loaded() || !shown.contains(x, y))
        return;
    // A zoom keeps a follow: the view zooms about the battlefield's centre,
    // where the follow keeps its point, and the follow goes on. Otherwise it
    // zooms about the point.
    if (followed())
        focus_on_centre();
    else
        state_->zoom_focus = {follow_pointer, x, y};
    state_->zoom_target = step_target(steps);
}

bool BattleCamera::take_wheel(const keys::InputEvent& event, const CameraPointer& pointer) {
    // With the Mouse wheel zoom setting off the wheel does nothing here.
    if (!state_->settings.wheel_zoom || event.kind != keys::InputKind::wheel)
        return false;
    const float steps = zoom_amount(pointer.wheel, event.modifiers);
    if (!std::isfinite(steps) || steps == 0.0F || !viewport().contains(pointer.x, pointer.y))
        return false;
    zoom_by_steps(steps, pointer.x, pointer.y, true);
    return true;
}

void BattleCamera::move_pointer(float x, float y) {
    if (state_->zoom_focus.follows_pointer)
        state_->zoom_focus = {true, x, y};
}

void BattleCamera::take_offered_zoom() {
    // A held picture keeps the zoom and the target it was copied with.
    if (adapter_.zoom_range == nullptr || held() || !viewport().loaded())
        return;
    const auto offered = adapter_.zoom_range(adapter_.context);
    if (!offered || !(state_->zoom < (*offered)[0]))
        return;
    const float least = (*offered)[0];
    state_->zoom_target = least;
    focus_on_centre();
    const CameraArea area = adapter_.play_area(adapter_.context);
    zoom_view(least, static_cast<double>(area.width) / 2.0, static_cast<double>(area.height) / 2.0);
}

void BattleCamera::ease_zoom(const CameraFrame& frame) {
    // A script sets the zoom of every frame itself, and a held picture stays
    // in the frame it was copied from.
    if (scripted() || held())
        return;
    // The limits move with the renderer, the window, the map and the zoom's
    // settings: the target keeps within them, and a view zoomed past them
    // eases back within them about the battlefield's centre.
    State& now = *state_;
    const auto [least, most] = zoom_range();
    now.zoom_target = std::clamp(now.zoom_target, least, most);
    take_offered_zoom();
    if (now.zoom < least || now.zoom > most)
        focus_on_centre();
    // Seconds since the zoom last eased, from the frames' times.
    float seconds = kFirstZoomStep;
    if (now.zoom_clock_valid && frame.time_ns >= now.zoom_clock) {
        seconds = static_cast<float>(
            static_cast<double>(frame.time_ns - now.zoom_clock) / kNanosecondsPerSecond
        );
        seconds = std::clamp(seconds, 0.0F, kLongestZoomStep);
    }
    now.zoom_clock = frame.time_ns;
    now.zoom_clock_valid = true;
    const Viewport shown = viewport();
    if (!shown.loaded() || (now.zoom == now.zoom_target && !now.minimap_target))
        return;
    const double part = 1.0 - std::exp(-static_cast<double>(kZoomLerpHz * seconds));
    const double step = std::min(kOverviewStep, part);
    if (now.zoom == now.zoom_target) {
        const auto target = *now.minimap_target;
        const auto from = view_place();
        const auto to = within_limits(target[0], target[1]);
        if (to && std::hypot((*to)[0] - from[0], (*to)[1] - from[1]) * shown.zoom > 0.5) {
            place(std::lerp(from[0], (*to)[0], step), std::lerp(from[1], (*to)[1], step));
            now.minimap_target = target;
        } else {
            set_position(target[0], target[1], now.camera_flags);
        }
        return;
    }
    // Normally the scale eases by its logarithm. Whole map can cross many
    // scales in one gesture. Limit both the screen distance travelled and
    // the magnification of a small map in one frame.
    const double target = now.zoom_target;
    float zoom;
    if (now.settings.max_zoom_out == choices::ZoomOutLimit::whole_map) {
        const double change = std::min(std::abs(target - shown.zoom), shown.zoom) * step;
        const double eased = shown.zoom + std::copysign(change, target - shown.zoom);
        zoom = std::abs(target - eased) < kOverviewArrival ? now.zoom_target
                                                           : static_cast<float>(eased);
    } else {
        const double from = std::log(shown.zoom);
        const double to = std::log(target);
        const double eased = from + (to - from) * part;
        zoom = std::abs(to - eased) < kZoomArrival ? now.zoom_target
                                                   : static_cast<float>(std::exp(eased));
    }
    // The focus where it is this frame, within the battlefield.
    zoom_view(
        zoom,
        std::clamp(
            static_cast<double>(now.zoom_focus.x) - static_cast<double>(shown.area.left),
            0.0,
            static_cast<double>(shown.area.width)
        ),
        std::clamp(
            static_cast<double>(now.zoom_focus.y) - static_cast<double>(shown.area.top),
            0.0,
            static_cast<double>(shown.area.height)
        ),
        step
    );
    // A followed point, which every zoom leaves followed, stays at the centre
    // as the zoom eases, or as near it as the limits let the view go, while a
    // menu holds the battle too.
    follow();
}

void BattleCamera::zoom_view(float zoom, double focus_x, double focus_y, double step) {
    const Viewport before = viewport();
    if (held() || !before.loaded() || !(zoom > 0.0F))
        return;
    const bool whole = state_->settings.max_zoom_out == choices::ZoomOutLimit::whole_map &&
                       !scripted() && !followed();
    const double fit =
        whole ? whole_map_zoom(before.map[0], before.map[1], before.area.width, before.area.height)
              : 0.0;
    // Start centring when half the map fits, or as soon as the wheel
    // asks for the whole map in one go.
    const bool approaching = whole && zoom < before.zoom && before.zoom > fit &&
                             (before.zoom <= 2 * fit || state_->zoom_target <= fit);
    if (approaching) {
        // With no room past the edge each axis has to be centred as soon
        // as it fits, even if the other axis still has a long way to go.
        const bool on_map = edge_share() == 0.0;
        const double fit_x = on_map ? double(before.area.width) / before.map[0] : fit;
        const double fit_z = on_map ? double(before.area.height) / before.map[1] : fit;
        // A turned view is over the middle of the map when the ground in its
        // own middle is, which settle_turn holds within the same limits.
        auto from = view_place();
        std::array<double, 2> aside{};
        if (shows_turn()) {
            if (const auto middle = middle_ground(true)) {
                const auto classic = classic_place(ground_pixels(*middle));
                aside = {from[0] - classic[0], from[1] - classic[1]};
                from = within_limits(classic[0], classic[1]).value_or(classic);
            }
        }
        const double dx = (from[0] - (before.map[0] - before.visible_x) / 2) * before.zoom;
        const double dz = (from[1] - (before.map[1] - before.visible_z) / 2) * before.zoom;
        // Screen pixels travelled per unit of zoom, until that axis fits.
        const double rate_x = before.zoom > fit_x ? dx / (before.zoom - fit_x) : 0.0;
        const double rate_z = before.zoom > fit_z ? dz / (before.zoom - fit_z) : 0.0;
        if (on_map && step > 0.0) {
            // Limit the length of the diagonal step. Below one screen
            // pixel let the scale finish crossing the first edge.
            const double budget = std::max(1.0, step * std::hypot(dx, dz));
            const double rate = std::hypot(rate_x, rate_z);
            if (rate * (before.zoom - zoom) > budget)
                zoom = static_cast<float>(before.zoom - budget / rate);
        }
        state_->zoom = zoom;
        const Viewport after = viewport();
        // On an odd span the middle pixel is half a pixel from the exact
        // centre. If both the map and the focus are already in the middle,
        // keep the point under the pointer where the margins allow it.
        const auto keep_focus = [&](double distance, double focus, int span, int map) {
            const double margin = (span - map * fit) / 2;
            return !on_map && !shows_turn() && margin >= kSameMiddle &&
                   std::abs(distance) <= kSameMiddle && std::abs(focus - span / 2.0) <= kSameMiddle;
        };
        const double x =
            aside[0] + (keep_focus(dx, focus_x, before.area.width, before.map[0])
                            ? from[0] + focus_x / before.zoom - focus_x / after.zoom
                            : (after.map[0] - after.visible_x) / 2 +
                                  rate_x * std::max(0.0, after.zoom - fit_x) / after.zoom);
        const double z =
            aside[1] + (keep_focus(dz, focus_y, before.area.height, before.map[1])
                            ? from[1] + focus_y / before.zoom - focus_y / after.zoom
                            : (after.map[1] - after.visible_z) / 2 +
                                  rate_z * std::max(0.0, after.zoom - fit_z) / after.zoom);
        put_exact(x, z);
        remember_view(x, z);
        return;
    }
    // A turned picture shows other ground under the focus than the classic
    // one does there. A follow keeps its own point in the middle.
    if (shows_turn() && !scripted() && !followed()) {
        place_turned_zoom(
            zoom,
            static_cast<float>(before.area.left + focus_x),
            static_cast<float>(before.area.top + focus_y)
        );
        return;
    }
    // The exact map point under the focus, which stays under it.
    const auto from = view_place();
    const double point_x = from[0] + focus_x / before.zoom;
    const double point_z = from[1] + focus_y / before.zoom;
    state_->zoom = zoom;
    const Viewport after = viewport();
    const double share = edge_share();
    // At half the battlefield past the map's edges, the zoom keeps the point
    // under the pointer wherever the view goes; less keeps the view within
    // the limits wherever the point goes.
    const bool past_limits =
        share == choices::past_map_edge_share(choices::ViewPastMapEdge::one_half);
    const auto along = [&](double point, double focus, double visible, int32_t map, double centre) {
        const double place = point - focus / after.zoom;
        // A point of the map keeps it in view, wherever the view goes.
        if (past_limits && point >= 0.0 && point <= static_cast<double>(map))
            return place;
        return held_view(place, visible, static_cast<double>(map), share, hold_from(centre));
    };
    double x = along(point_x, focus_x, after.visible_x, after.map[0], state_->view_hold.centre_x);
    double z = along(point_z, focus_y, after.visible_z, after.map[1], state_->view_hold.centre_z);
    // The lines above are the classic view, which keeps a centre past the
    // closer limits. The turned view cannot draw that frame: a zoom in pulls
    // the centre back within the limits this zoom draws. A zoom out, and a
    // zoom that is already inside, are left as they were.
    if (!scripted() && shows_turn() && after.zoom > before.zoom) {
        const auto limited = within_turned_limits(x, z);
        if (limited && (!same_place((*limited)[0], x) || !same_place((*limited)[1], z))) {
            x = (*limited)[0];
            z = (*limited)[1];
        }
    }
    put_exact(x, z);
    remember_view(x, z);
}

void BattleCamera::zoom_about(float factor, float x, float y) {
    const Viewport shown = viewport();
    if (!shown.loaded() || scripted() || held() || !(factor > 0.0F))
        return;
    // A zoom keeps a follow: it zooms about the battlefield's centre, where
    // the follow keeps its point, and the follow goes on.
    if (followed()) {
        x = shown.centre_x();
        y = shown.centre_y();
    }
    // A point off the battlefield zooms about the nearest point on it.
    const double focus_x = std::clamp(
        static_cast<double>(x) - static_cast<double>(shown.area.left),
        0.0,
        static_cast<double>(std::max(1, shown.area.width))
    );
    const double focus_y = std::clamp(
        static_cast<double>(y) - static_cast<double>(shown.area.top),
        0.0,
        static_cast<double>(std::max(1, shown.area.height))
    );
    // The zoom and its target together: nothing eases, so the map stays
    // under the fingers.
    const auto [least, most] = zoom_range();
    const float zoom = std::clamp(state_->zoom * factor, least, most);
    state_->zoom_focus = {false, x, y};
    zoom_view(zoom, focus_x, focus_y);
    state_->zoom_target = zoom;
}

// The turn.

const live::State& BattleCamera::pose() const {
    return state_->pose;
}

bool BattleCamera::turned() const {
    return state_->pose.yaw_degrees != 0 || state_->pose.pitch_degrees != 0;
}

void BattleCamera::end_drag() {
    state_->dragging = false;
    state_->drag_button = 0;
}

void BattleCamera::classic_pose() {
    live::reset(state_->pose);
    end_drag();
    state_->pivot_held = false;
}

void BattleCamera::settle_turn() {
    if (shows_turn())
        pull_place();
    else
        restore_place();
}

void BattleCamera::refuse_turn() {
    classic_pose();
    restore_place();
}

void BattleCamera::show_classic() {
    const bool was_turned = shows_turn();
    classic_pose();
    if (was_turned)
        restore_place();
}

void BattleCamera::straighten() {
    // A script's shot and a held picture keep the place they have.
    if (!shows_turn() || scripted() || held()) {
        show_classic();
        return;
    }
    const auto middle = middle_ground(true);
    classic_pose();
    // The view stays where the turn, the scroll and the zoom left it, not
    // where it lay before the turn pulled it in.
    state_->classic_kept = false;
    // A zoom still easing goes on about what is now the middle.
    focus_on_centre();
    if (!middle)
        return;
    const auto classic = classic_place(ground_pixels(*middle));
    const auto to = within_limits(classic[0], classic[1]);
    if (!to)
        return;
    put_exact((*to)[0], (*to)[1]);
    remember_view((*to)[0], (*to)[1]);
}

std::optional<GroundPoint> BattleCamera::drawn_middle() const {
    const Viewport shown = viewport();
    const live::View view = undrawn_view(view_place());
    live::Matrix matrix{};
    if (!state_->pivot_held || adapter_.ground_hit == nullptr ||
        adapter_.ground_projection == nullptr || !shown.loaded() ||
        !live::projection(state_->pose, view, matrix))
        return std::nullopt;
    // The picture the ground is read from had this turn, tilt and zoom, and
    // the same middle. A game may aim the view more than once before it draws.
    const auto pictured = adapter_.ground_projection(adapter_.context);
    if (!pictured)
        return std::nullopt;
    const live::Matrix& last = *pictured;
    for (const std::size_t term : {0U, 1U, 2U, 4U, 5U, 6U})
        if (last[term] != matrix[term])
            return std::nullopt;
    const auto [column, row] = live::screen_point(last, view.focus_x, view.focus_y, view.focus_z);
    if (std::abs(static_cast<float>(column) - view.screen_x) > kSameMiddle ||
        std::abs(static_cast<float>(row) - view.screen_y) > kSameMiddle)
        return std::nullopt;
    return adapter_.ground_hit(adapter_.context, shown.centre_x(), shown.centre_y());
}

std::optional<GroundPoint> BattleCamera::middle_ground(bool as_drawn) const {
    if (as_drawn) {
        if (const auto drawn = drawn_middle())
            return drawn;
    }
    const Viewport shown = viewport();
    const live::View view = undrawn_view(view_place());
    live::Matrix matrix{};
    if (!shown.loaded() || !live::projection(state_->pose, view, matrix))
        return std::nullopt;
    return step_to_ground(matrix, shown.centre_x(), shown.centre_y(), view.focus_y, true);
}

void BattleCamera::pull_place() {
    // A held picture keeps the place it was copied from. A script's shot
    // stays where it was aimed. The classic view is not pulled: its place
    // and its remembered centre are what a turn back shows.
    if (scripted() || held() || !shows_turn())
        return;
    State& now = *state_;
    const auto from = view_place();
    if (!viewport().loaded())
        return;
    const auto limited = settled_turn(from);
    const auto at = [&from](double x, double z) {
        return same_place(from[0], x) && same_place(from[1], z);
    };
    const bool outside = limited != from;
    if (now.classic_kept && at(now.pulled_x, now.pulled_z)) {
        // Turned on from there, uneven ground can bring the middle out again.
        if (outside) {
            now.pulled_x = limited[0];
            now.pulled_z = limited[1];
            put_exact(now.pulled_x, now.pulled_z);
        }
        return;
    }
    if (now.classic_kept) {
        if (!outside) {
            // The turned view has moved. Turning back keeps this place.
            now.classic_kept = false;
            return;
        }
    } else if (!outside) {
        return;
    }
    // Outside, somewhere other than where a turn pulled it before: that
    // place is the classic one to come back to.
    if (!now.classic_kept || !at(now.classic_x, now.classic_z)) {
        now.classic_x = from[0];
        now.classic_z = from[1];
        now.classic_hold = now.view_hold;
    }
    now.classic_kept = true;
    now.pulled_x = limited[0];
    now.pulled_z = limited[1];
    put_exact(now.pulled_x, now.pulled_z);
}

void BattleCamera::restore_place() {
    // A script's shot and a held picture keep the place they have.
    if (scripted() || held() || !state_->classic_kept)
        return;
    const auto from = view_place();
    state_->classic_kept = false;
    if (!same_place(from[0], state_->pulled_x) || !same_place(from[1], state_->pulled_z))
        return;
    put_exact(state_->classic_x, state_->classic_z);
    state_->view_hold = state_->classic_hold;
}

void BattleCamera::turn_pose(float yaw_degrees, float pitch_degrees) {
    // The first movement that turns the view pulls a classic place past this
    // zoom's limits in, so the frame is drawn. Back at the classic angles,
    // that place returns when nothing moved it.
    const bool was_turned = shows_turn();
    live::orbit(state_->pose, yaw_degrees, pitch_degrees);
    if (!was_turned && shows_turn())
        pull_place();
    else if (was_turned && !shows_turn())
        restore_place();
}

void BattleCamera::turn_by(float yaw_degrees, float pitch_degrees) {
    if (held())
        return;
    // A fresh pose is locked. A drag reads the setting at its start; a turn
    // does the same before it moves.
    live::set_unlocked(state_->pose, state_->settings.unlocked_camera);
    end_drag();
    turn_pose(yaw_degrees, pitch_degrees);
}

bool BattleCamera::turn_to(float yaw_degrees, float pitch_degrees) {
    if (held())
        return false;
    const bool was_turned = shows_turn();
    state_->pose = {yaw_degrees, pitch_degrees, state_->pose.unlocked};
    // Held within the wider range by the camera's own limits, so that the
    // projection takes the angles as they are.
    live::set_unlocked(state_->pose, true);
    end_drag();
    state_->pivot_held = false;
    if (!was_turned && turned())
        pull_place();
    else if (was_turned && !turned())
        restore_place();
    return turned();
}

void BattleCamera::restore_turn(const live::State& pose) {
    const bool was_turned = shows_turn();
    state_->pose = pose;
    live::set_unlocked(state_->pose, pose.unlocked);
    if (was_turned && !shows_turn())
        restore_place();
}

live::View BattleCamera::undrawn_view(const std::array<double, 2>& from) const {
    const Viewport shown = viewport();
    const double centre_x = from[0] + shown.visible_x / 2.0;
    const double centre_z = from[1] + shown.visible_z / 2.0;
    const auto on_map = [](double place, int32_t map) {
        return static_cast<int32_t>(
            std::clamp(std::floor(place), 0.0, static_cast<double>(std::max(map - 1, 0)))
        );
    };
    const float height =
        state_->pivot_held ? state_->view.focus_y
        : shown.loaded()
            ? adapter_.height_at(
                  adapter_.context, on_map(centre_x, shown.map[0]), on_map(centre_z, shown.map[1])
              )
            : 0.0F;
    return live::View{
        static_cast<float>(centre_x),
        height,
        static_cast<float>(centre_z) + height * kHeightLift,
        static_cast<float>(shown.area.width) * 0.5F,
        static_cast<float>(shown.area.height) * 0.5F,
        static_cast<float>(shown.zoom)
    };
}

std::optional<live::Matrix> BattleCamera::projection() const {
    if (state_->drawn)
        return state_->projection;
    const Viewport shown = viewport();
    if (!shown.loaded())
        return std::nullopt;
    live::Matrix matrix{};
    if (!live::projection(state_->pose, undrawn_view(view_place()), matrix))
        return std::nullopt;
    return matrix;
}

std::optional<GroundPoint> BattleCamera::pick(float x, float y) const {
    if (!shows_turn())
        return std::nullopt;
    if (adapter_.ground_hit != nullptr) {
        if (const auto drawn = adapter_.ground_hit(adapter_.context, x, y))
            return drawn;
    }
    const Viewport shown = viewport();
    const auto matrix = projection();
    if (!matrix || !shown.contains(x, y))
        return std::nullopt;
    return step_to_ground(*matrix, x, y, state_->view.focus_y, false);
}

std::optional<GroundPoint> BattleCamera::step_to_ground(
    const live::Matrix& matrix, float x, float y, float height, bool past_edge
) const {
    const Viewport shown = viewport();
    const auto on_map = [](float place, int32_t map) {
        return static_cast<int32_t>(
            std::clamp(place, 0.0F, static_cast<float>(std::max(map - 1, 0)))
        );
    };
    // The ground's height moves the point the pointer's ray meets, and that
    // point's height moves it again, by less each time.
    float map_x{};
    float map_z{};
    for (int pass = 0; pass < kPickPasses; ++pass) {
        if (!live::world_at_height(
                matrix,
                x - static_cast<float>(shown.area.left),
                y - static_cast<float>(shown.area.top),
                height,
                map_x,
                map_z
            ))
            return std::nullopt;
        if (!past_edge &&
            (!(map_x >= 0.0F) || !(map_z >= 0.0F) || map_x >= static_cast<float>(shown.map[0]) ||
             map_z >= static_cast<float>(shown.map[1])))
            return std::nullopt;
        height = adapter_.height_at(
            adapter_.context, on_map(map_x, shown.map[0]), on_map(map_z, shown.map[1])
        );
    }
    return GroundPoint{
        static_cast<int32_t>(map_x * kPointScale),
        static_cast<int32_t>(height * kPointScale),
        static_cast<int32_t>(map_z * kPointScale)
    };
}

bool BattleCamera::take_drag(const keys::InputEvent* event, const CameraPointer& pointer) {
    State& now = *state_;
    if (!now.settings.allow_full_3d || !now.renderer.turned_drawable)
        return false;
    const Viewport shown = viewport();
    if (!shown.loaded())
        return false;
    // A panel or text entry ends the drag, including when its button is
    // released while that panel owns the pointer.
    if (pointer.focus_lost ||
        (adapter_.input_owned != nullptr && adapter_.input_owned(adapter_.context))) {
        end_drag();
        return false;
    }
    const bool button = event != nullptr && event->kind == keys::InputKind::button;
    if (button && !event->down && now.drag_button != 0 && event->button == now.drag_button) {
        end_drag();
        return true;
    }
    const bool on_battlefield = shown.contains(pointer.x, pointer.y);
    if (button && event->down && on_battlefield) {
        const Drag drag = drag_for(event->button, event->modifiers);
        // While an order or a building is armed, the select button's press
        // places it. The other buttons still orbit or pan.
        const bool places = event->button == role_button("pointer.select") &&
                            adapter_.order_armed != nullptr &&
                            adapter_.order_armed(adapter_.context);
        if (drag != Drag::none && !places) {
            // A held picture is not panned or turned by the pointer.
            if (held())
                return true;
            live::set_unlocked(now.pose, now.settings.unlocked_camera);
            now.dragging = true;
            now.drag_button = event->button;
            now.orbiting = drag == Drag::orbit;
            return true;
        }
    }
    if (event == nullptr && pointer.moved && now.dragging) {
        if (held())
            end_drag();
        else
            drag_to(pointer);
        return true;
    }
    if (!shows_turn() || event == nullptr || event->kind != keys::InputKind::wheel ||
        !on_battlefield)
        return false;
    // A held picture keeps its zoom. The wheel is taken.
    if (!held() && now.settings.wheel_zoom)
        zoom_turned(*event, pointer);
    return true;
}

bool BattleCamera::asks_orbit(const keys::InputEvent& event, const CameraPointer& pointer) const {
    const State& now = *state_;
    if (!now.settings.allow_full_3d || event.kind != keys::InputKind::button || !event.down)
        return false;
    if (adapter_.input_owned != nullptr && adapter_.input_owned(adapter_.context))
        return false;
    const Viewport shown = viewport();
    if (!shown.loaded() || !shown.contains(pointer.x, pointer.y))
        return false;
    const bool places = event.button == role_button("pointer.select") &&
                        adapter_.order_armed != nullptr && adapter_.order_armed(adapter_.context);
    return !places && drag_for(event.button, event.modifiers) == Drag::orbit;
}

void BattleCamera::drag_to(const CameraPointer& pointer) {
    State& now = *state_;
    // Invert 3D camera rotation and Invert 3D camera pan turn the drag
    // round; the pointer itself still moves as the mouse does.
    const camera_inversion::Inversion inversion{
        .pan = now.settings.invert_pan,
        .rotation = now.settings.invert_rotation,
        .zoom = now.settings.invert_zoom,
    };
    if (now.orbiting) {
        const auto turn = camera_inversion::orbit_drag(
            {pointer.dx * live::orbit_degrees_per_pixel,
             pointer.dy * live::orbit_degrees_per_pixel},
            inversion
        );
        turn_pose(turn.x, turn.y);
        return;
    }
    const auto ground = camera_inversion::pan_drag({pointer.dx, pointer.dy}, inversion);
    const auto drawn = projection();
    float dx{};
    float dz{};
    if (!drawn || !live::pan_delta(*drawn, ground.x, ground.y, dx, dz))
        return;
    const auto from = view_place();
    const auto to =
        held_turned_place(from[0] - static_cast<double>(dx), from[1] - static_cast<double>(dz));
    put_exact(to[0], to[1]);
    // The next pan widens from this place, which is on the map.
    const auto placed = view_place();
    remember_view(placed[0], placed[1]);
}

void BattleCamera::zoom_turned(const keys::InputEvent& event, const CameraPointer& pointer) {
    State& now = *state_;
    const float steps = zoom_amount(pointer.wheel, event.modifiers);
    if (!std::isfinite(steps) || steps == 0.0F)
        return;
    if (now.settings.max_zoom_out == choices::ZoomOutLimit::whole_map) {
        end_follow();
        zoom_by_steps(steps, pointer.x, pointer.y, false);
        return;
    }
    const float zoom = step_target(steps);
    end_follow();
    now.zoom_focus = {false, pointer.x, pointer.y};
    place_turned_zoom(zoom, pointer.x, pointer.y);
    now.zoom_target = now.zoom;
}

void BattleCamera::place_turned_zoom(float zoom, float x, float y) {
    State& now = *state_;
    const auto anchor = pick(x, y);
    const CameraArea area = adapter_.play_area(adapter_.context);
    // From where the view lies now. The turned view last drawn can be from
    // before a jump, a scroll or a pan, or from an earlier turn elsewhere.
    live::View view = undrawn_view(view_place());
    const float anchor_height = anchor ? static_cast<float>(anchor->y) / kPointScale : view.focus_y;
    if (!live::zoom_about(
            now.pose,
            view,
            zoom,
            x - static_cast<float>(area.left),
            y - static_cast<float>(area.top),
            anchor_height
        ))
        return;
    now.zoom = zoom;
    const float half_width = static_cast<float>(area.width) / (2 * zoom);
    const float half_height = static_cast<float>(area.height) / (2 * zoom);
    // The place stays within the limits of this zoom. A zoom in pulls a
    // centre the wider view left past them back inside, which is a frame
    // the card can draw, and the next pan widens from that held place.
    const float lifted = view.focus_z - view.focus_y * kHeightLift;
    const auto to = held_turned_place(
        static_cast<double>(view.focus_x - half_width), static_cast<double>(lifted - half_height)
    );
    put_exact(to[0], to[1]);
    const auto placed = view_place();
    remember_view(placed[0], placed[1]);
    if (now.drawn) {
        // The next frame is drawn from there, with the shake.
        const auto shaken = shake();
        now.view = undrawn_view(placed);
        now.view.focus_x += static_cast<float>(shaken[0]);
        now.view.focus_z += static_cast<float>(shaken[1]);
        now.drawn = live::projection(now.pose, now.view, now.projection);
    }
}

// The actions a key fires.

bool BattleCamera::take_action(std::string_view id, const keys::InputEvent* event) {
    State& now = *state_;
    const int stored = saved_view_number(id, "camera.bookmark-set-");
    const int recalled = saved_view_number(id, "camera.bookmark-go-");
    const bool zooms =
        id == "camera.zoom-in-key" || id == "camera.zoom-out-key" || id == "camera.zoom-reset";
    const bool turns = id == "camera.classic-view" || id == "camera.unlocked";
    const bool reports = id == "camera.next-report" && adapter_.next_report != nullptr;
    if ((stored == 0 && recalled == 0 && !zooms && !turns && !reports) || !viewport().loaded())
        return false;
    if (event != nullptr && adapter_.game_key_claims != nullptr &&
        adapter_.game_key_claims(adapter_.context, *event))
        return false;
    if (reports) {
        adapter_.next_report(adapter_.context);
        return true;
    }
    if (stored != 0) {
        const auto view = view_camera();
        if (adapter_.store_view != nullptr)
            adapter_.store_view(adapter_.context, stored - 1, view[0], view[1]);
        else
            now.saved[static_cast<std::size_t>(stored - 1)] = {true, view[0], view[1]};
        return true;
    }
    if (recalled != 0) {
        std::optional<std::array<int32_t, 2>> view;
        const auto& kept = now.saved[static_cast<std::size_t>(recalled - 1)];
        if (adapter_.recall_view != nullptr)
            view = adapter_.recall_view(adapter_.context, recalled - 1);
        else if (kept.held)
            view = {kept.x, kept.z};
        if (view) {
            end_follow();
            set_position((*view)[0], (*view)[1], 0);
        }
        return true;
    }
    if (zooms) {
        // Mouse wheel zoom off is the game's own scale: the key is taken and
        // the view stays where it is, as a held picture's does.
        if (held() || !now.settings.wheel_zoom)
            return true;
        if (id == "camera.zoom-reset")
            ease_zoom_to(kDefaultBattlefieldZoom);
        else
            zoom_by_steps(id == "camera.zoom-in-key" ? 1.0F : -1.0F);
        return true;
    }
    // Where no turned view can be drawn, or something else takes the letters,
    // the keys stay the game's.
    if (!now.settings.allow_full_3d || !now.renderer.turned_drawable ||
        (adapter_.input_owned != nullptr && adapter_.input_owned(adapter_.context)))
        return false;
    if (held())
        return true;
    if (id == "camera.classic-view") {
        straighten();
    } else {
        now.settings.unlocked_camera = !now.settings.unlocked_camera;
        live::set_unlocked(now.pose, now.settings.unlocked_camera);
    }
    return true;
}

} // namespace oa::app
