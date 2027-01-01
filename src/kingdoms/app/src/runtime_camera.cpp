// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's view under the mouse: the middle-button pan, the wheel's zoom
// and the camera chords of the player's key layout, all through the shared
// battle camera.

#include "match_setup.hpp"

#include "match_keys.hpp"
#include "match_terrain.hpp"
#include "match_walk.hpp"
#include "runtime_camera.hpp"
#include "window.hpp"

#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/camera_inversion.hpp"
#include "oa/app/shell/camera_view.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/middle_pan.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/settings_store.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/footprints.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/present/live_camera.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/settings/profile.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

namespace keys = oa::ui::key_bindings;
namespace library = oa::data::key_library;
namespace choices = oa::ui::engine_settings;

/// The panels beside and below the playfield, as the desktop's bounds leave them.
constexpr int32_t panel_columns = 128;
constexpr int32_t panel_rows = 48;
constexpr int32_t shift_key = 0x198;
constexpr int32_t control_key = 0x199;

[[nodiscard]] match_calls::Setup& setup_of(void* context) {
    return *static_cast<match_calls::Setup*>(context);
}

/// The row of the installed key table that keeps a key from the camera, or null.
///
/// Alt with a letter is the camera's. The table numbers a letter without
/// looking at Alt, and would otherwise take the turned view's own keys.
[[nodiscard]] const TableRow*
claiming_row(const match_calls::Setup& state, const keys::InputEvent& event) {
    if (event.kind != keys::InputKind::key)
        return nullptr;
    const bool letter = event.key_code >= 'a' && event.key_code <= 'z';
    if (letter && (event.modifiers & keys::Modifier::alt) != 0)
        return nullptr;
    return state.battle_keys.row_for(event);
}

/// Draws the world at one size into a rectangle of the screen's picture at another.
void scale_world(
    const present::surface::Frame& world,
    int32_t columns,
    int32_t rows,
    present::surface::Frame& screen,
    const present::core::PictureRect& area
) {
    const int32_t width = area.x2 - area.x1 + 1;
    const int32_t height = area.y2 - area.y1 + 1;
    std::vector<int32_t> column(static_cast<std::size_t>(width));
    for (int32_t x = 0; x < width; ++x)
        column[static_cast<std::size_t>(x)] = x * columns / width;
    for (int32_t y = 0; y < height; ++y) {
        const uint16_t* from =
            world.pixels() + static_cast<std::ptrdiff_t>(y * rows / height) * world.stride();
        uint16_t* to =
            screen.pixels() + static_cast<std::ptrdiff_t>(area.y1 + y) * screen.stride() + area.x1;
        for (const int32_t x : column)
            *to++ = from[x];
    }
}

} // namespace

CameraChoices read_camera_choices(
    const std::optional<std::filesystem::path>& preferences,
    const std::filesystem::path& keys_folder,
    std::string_view mod,
    const RunKeys& run_keys
) {
    CameraChoices made;
#ifdef __APPLE__
    made.platform.primary_is_meta = true;
#endif
    made.keyboard = player_keyboard();
    oa::platform::preferences::Values values;
    if (preferences)
        values = oa::platform::preferences::load(*preferences);
    made.settings = oa::ui::settings::read_profile_settings(values, {}).current;

    const auto stored = [&](const std::string& name) {
        const auto found = values.find(name);
        return found == values.end() ? std::string{} : found->second;
    };
    const auto listing = library::list_installed(keys_folder);
    keys::LoadInput input;
    input.reset = run_keys.reset;
    input.asked = run_keys.asked;
    input.opened = run_keys.opened ? &*run_keys.opened : nullptr;
    const std::string preference(keys::layout_preference);
    input.preferred = stored(preference);
    if (!mod.empty())
        input.preferred_for_mod = stored(preference + "." + std::string(mod));
    input.listing = &listing;
    made.keys = keys::load_key_bindings(input);
    return made;
}

namespace match_calls {

namespace {

/// The furthest zoom out at which the view still lies on the map.
[[nodiscard]] float furthest_zoom(const Setup& state, const present::core::PictureRect& area) {
    constexpr float detail_limit = 0.5F;
    const auto share = [](int32_t shown, int32_t map) {
        return map > 0 ? static_cast<float>(shown) / static_cast<float>(map) : 1.0F;
    };
    const auto& game = state.game;
    return std::min(
        1.0F,
        std::max(
            {detail_limit,
             share(area.x2 - area.x1 + 1, static_cast<int32_t>(game.screen_div_x)),
             share(area.y2 - area.y1 + 1, static_cast<int32_t>(game.screen_div_y))}
        )
    );
}

/// The facts the shared camera asks of a Kingdoms match.
[[nodiscard]] oa::app::CameraAdapter camera_adapter(Setup& state) {
    oa::app::CameraAdapter adapter;
    adapter.context = &state;
    adapter.play_area = [](void* context) {
        const auto& area = battle_screen_area(setup_of(context));
        return oa::app::CameraArea{area.x1, area.y1, area.x2 - area.x1 + 1, area.y2 - area.y1 + 1};
    };
    adapter.shown_map = [](void* context) {
        const auto& game = setup_of(context).game;
        return std::array<int32_t, 2>{
            static_cast<int32_t>(game.screen_div_x), static_cast<int32_t>(game.screen_div_y)
        };
    };
    adapter.height_at = [](void* context, int32_t map_x, int32_t map_z) {
        return static_cast<float>(battle_height(setup_of(context), MapPixel{map_x, map_z}));
    };
    adapter.scroll_distance = [](void* context, uint64_t elapsed_ns) {
        const auto speed = setup_of(context).options.scroll_speed;
        return oa::app::frame_pacing::scroll_distance(
            static_cast<uint8_t>(std::clamp<int32_t>(speed, 0, UINT8_MAX)), elapsed_ns
        );
    };
    adapter.start_view = [](void* context) -> std::optional<std::array<int32_t, 2>> {
        const auto& game = setup_of(context).game;
        return std::array<int32_t, 2>{game.view_x, game.view_y};
    };
    adapter.follow_stopped = [](void* context) {
        auto& setup = setup_of(context);
        present::view::render_clear_view_focus(setup.game);
        if (setup.camera)
            setup.camera->clear_chase();
    };
    adapter.game_key_claims = [](void* context, const keys::InputEvent& event) {
        return claiming_row(setup_of(context), event) != nullptr;
    };
    adapter.next_report = [](void* context) {
        auto& setup = setup_of(context);
        present::view::ReportViewHooks hooks{};
        hooks.place.context = &setup.view_radar;
        hooks.place.place_view =
            [](void* radar, KingdomsGame& active, int32_t x, int32_t y, int32_t aim) {
                present::view::render_set_view_or_target(
                    active, x, y, aim, *static_cast<const present::view::ViewRadarHooks*>(radar)
                );
            };
        present::view::render_center_view_on_last_report(
            setup.game, {setup.slots.data(), setup.slots.size()}, hooks
        );
    };
    adapter.view_placed = [](void* context, const oa::app::PlacedView& view) {
        auto& setup = setup_of(context);
        auto& game = setup.game;
        const auto inset =
            setup.camera ? setup.camera->shown_corner_inset() : std::array<int32_t, 2>{};
        const int32_t x = view.x - inset[0];
        const int32_t z = view.z - inset[1];
        if (view.followed) {
            game.view_x = x;
            game.view_y = z;
            present::view::render_clamp_view_origin(game, setup.view_radar);
        } else {
            present::view::render_set_view_or_target(game, x, z, 0, setup.view_radar);
        }
        if (setup.camera)
            setup.camera->note_asked_view(x, z);
    };
    adapter.store_view = [](void* context, int32_t slot, int32_t, int32_t) {
        present::view::render_store_camera_preset(setup_of(context).game, slot);
    };
    adapter.recall_view = [](void* context, int32_t slot) {
        return present::view::render_camera_preset(setup_of(context).game, slot);
    };
    adapter.followed_point = [](void* context) -> std::optional<oa::app::GroundPoint> {
        auto& setup = setup_of(context);
        if (!setup.camera)
            return std::nullopt;
        return setup.camera->followed_point();
    };
    adapter.ground_hit =
        [](void* context, float x, float y) -> std::optional<oa::app::GroundPoint> {
        auto& setup = setup_of(context);
        setup.picked_drawn_ground = false;
        if (!setup.picture || !setup.picture->choice)
            return std::nullopt;
        const auto& live = setup.picture->choice->live;
        if (live.ground_hit == nullptr)
            return std::nullopt;
        const auto& area = battle_screen_area(setup);
        const auto hit = live.ground_hit(
            live.context, x - static_cast<float>(area.x1), y - static_cast<float>(area.y1)
        );
        setup.picked_drawn_ground = hit.has_value();
        if (!hit)
            return std::nullopt;
        return oa::app::GroundPoint{(*hit)[0], (*hit)[1], (*hit)[2]};
    };
    // Photo mode offers its own range, whatever the player's limits are in play.
    adapter.zoom_range = [](void* context) -> std::optional<std::array<float, 2>> {
        const auto& photo = setup_of(context).photo;
        if (!photo)
            return std::nullopt;
        return photo->zoom_range;
    };
    adapter.ground_projection =
        [](void* context) -> std::optional<oa::app::renderer_live_camera::Matrix> {
        const auto& setup = setup_of(context);
        if (!setup.picture || !setup.picture->choice ||
            setup.picture->choice->live.ground_projection == nullptr)
            return std::nullopt;
        const auto& live = setup.picture->choice->live;
        return live.ground_projection(live.context);
    };
    adapter.shake_offset = [](void* context) {
        auto& setup = setup_of(context);
        if (!setup.camera)
            return std::array<int32_t, 2>{};
        return setup.camera->shake_offset();
    };
    return adapter;
}

/// Whether the end banner keeps the view from scrolling, as the old scroll read it.
[[nodiscard]] bool scroll_allowed(Setup& state) {
    ui::hud::ScrollHooks access{};
    access.context = &state;
    access.mutex = [](void* p) {
        auto& h = match(p).battle.hooks;
        return h.text_lock(h.context);
    };
    access.acquire = [](void* p, oa_ref32 lock) {
        auto& current = match(p);
        auto& h = current.battle.hooks;
        const auto& ui = h.enter(h.context, lock);
        const auto& pixels = current.software->backend.hooks.pixels;
        return pixels.refer(pixels.context, &ui);
    };
    access.release = [](void* p, oa_ref32 lock) {
        auto& h = match(p).battle.hooks;
        h.leave(h.context, lock);
    };
    access.root = [](void* p) { return match(p).battle_controls->desktop_records(); };
    return ui::hud::ui_hud_pick_end_banner(access);
}

} // namespace

/// Returns the interface the battle is played in, as the stock keys of the pointer know it.
static keys::PointerScheme pointer_scheme(const Setup& state) {
    return state.options.use_left_click != 0 ? keys::PointerScheme::left_click
                                             : keys::PointerScheme::right_click;
}

MatchCamera::MatchCamera(Setup& state, std::function<void(bool on)> keep_unlocked)
    : state_(state), keep_unlocked_(std::move(keep_unlocked)), screen_(state.play_area),
      camera_(camera_adapter(state)) {
}

void MatchCamera::choose(const CameraChoices& chosen) {
    settings_ = chosen.settings;
    camera_.configure(settings_);
    state_.megamap.wheel_zooms = settings_.wheel_zoom;
    state_.battle_keys.use(
        chosen.keys, chosen.platform, state_.keys, pointer_scheme(state_), chosen.keyboard
    );
    camera_.use_layout(state_.battle_keys.bindings(), chosen.platform);
    camera_.use_renderer(
        {.turned_drawable = false, .furthest_zoom = furthest_zoom(state_, screen_)}
    );
    platform_ = chosen.platform;
}

const oa::app::BattleCamera& MatchCamera::roles() {
    // The interface is a setting of the game's own, which can change as the battle runs.
    if (state_.battle_keys.set_scheme(pointer_scheme(state_)))
        camera_.use_layout(state_.battle_keys.bindings(), platform_);
    camera_.state().settings.left_click_orders = state_.options.use_left_click != 0;
    return camera_;
}

void MatchCamera::start_battle() {
    camera_.start_battle();
    fit();
}

bool MatchCamera::panning() const {
    return camera_.state().middle_pan.phase != oa::app::middle_pan::Phase::idle;
}

MatchCamera::PanReport::~PanReport() {
    const auto& state = camera.state_;
    if (camera.panning() != panned)
        *state.report << "Camera pan " << (panned ? "ended" : "started") << " at view "
                      << state.game.view_x << ',' << state.game.view_y << ".\n";
}

float MatchCamera::wheel(float notches) const noexcept {
    return oa::app::camera_inversion::wheel_zoom(notches, {.zoom = settings_.invert_mouse_zoom});
}

float MatchCamera::zoom() const {
    return camera_.zoom();
}

const oa::app::renderer_live_camera::State& MatchCamera::pose() const {
    return camera_.pose();
}

bool MatchCamera::turned() const {
    return camera_.turned();
}

std::optional<oa::app::renderer_live_camera::Matrix> MatchCamera::projection() const {
    return camera_.projection();
}

void MatchCamera::prepare_turned(
    const oa::app::LivePictureHooks& live, const oa::present::scene::TerrainSource& terrain
) {
    // A turn from a place past this zoom's limits is pulled in first.
    camera_.settle_turn();
    auto& state = camera_.state();
    turned_camera_ = live.prepare(
        live.context,
        {.terrain = &terrain,
         .pose = state.pose,
         .corner = camera_.view_place(),
         .zoom = camera_.zoom(),
         .width = screen_.x2 - screen_.x1 + 1,
         .height = screen_.y2 - screen_.y1 + 1,
         .pivot_held = state.pivot_held,
         .pivot_height = state.view.focus_y}
    );
    // The view turns about one height until it is straightened.
    state.pivot_held = true;
    if (turned_camera_)
        camera_.note_drawn(turned_camera_->view, turned_camera_->projection);
}

void MatchCamera::show_moved(
    const oa::app::LivePictureHooks& live,
    const oa::present::scene::TerrainSource& terrain,
    std::array<double, 2> shift
) {
    if (!turned_camera_)
        return;
    const auto& state = camera_.state();
    const auto corner = camera_.view_place();
    turned_camera_ = live.prepare(
        live.context,
        {.terrain = &terrain,
         .pose = state.pose,
         .corner = {corner[0] + shift[0], corner[1] + shift[1]},
         .zoom = camera_.zoom(),
         .width = screen_.x2 - screen_.x1 + 1,
         .height = screen_.y2 - screen_.y1 + 1,
         .pivot_held = state.pivot_held,
         .pivot_height = state.view.focus_y}
    );
}

std::optional<oa::app::LiveCamera> MatchCamera::above(
    const oa::app::LivePictureHooks& live,
    const oa::present::scene::TerrainSource& terrain,
    std::pair<int32_t, int32_t> corner
) const {
    if (turned() || !turned_drawable_)
        return std::nullopt;
    return live.prepare(
        live.context,
        {.terrain = &terrain,
         .corner = {static_cast<double>(corner.first), static_cast<double>(corner.second)},
         .zoom = camera_.zoom(),
         .width = screen_.x2 - screen_.x1 + 1,
         .height = screen_.y2 - screen_.y1 + 1}
    );
}

bool MatchCamera::screen_place(
    const sim::map::CellPoint& point, present::core::PicturePoint& at
) const {
    const auto inside = [&] {
        return screen_.x1 <= at.x && at.x <= screen_.x2 && screen_.y1 <= at.y && at.y <= screen_.y2;
    };
    if (!places_points())
        return inside();
    if (!turned_camera_) {
        const auto above = present::view::project_world_point(state_.game, point);
        const auto scaled = [&](int32_t pixel) {
            return static_cast<int32_t>(std::lround(static_cast<float>(pixel) * zoom()));
        };
        at = {scaled(above.x + beside_.x) + screen_.x1, scaled(above.y + beside_.y) + screen_.y1};
        return inside();
    }
    const auto pixels = [](int32_t fixed) {
        constexpr float fraction = 65536.0F;
        return static_cast<float>(fixed) / fraction;
    };
    const auto found = oa::app::renderer_live_camera::screen_point(
        turned_camera_->projection, pixels(point.x), pixels(point.y), pixels(point.z)
    );
    at = {found[0] + screen_.x1, found[1] + screen_.y1};
    return inside();
}

present::core::PicturePoint
MatchCamera::scaled_place(const present::core::PicturePoint& world) const {
    if (!zoomed())
        return world;
    const auto& area = state_.play_area;
    // The first screen pixel scale_world fills from this one's column or row.
    const auto scaled = [](int32_t at, int32_t shown, int32_t drawn) {
        return static_cast<int32_t>(
            std::floor(static_cast<double>(at) * shown / static_cast<double>(drawn))
        );
    };
    return {
        scaled(world.x, field_.x2 - field_.x1 + 1, area.x2 - area.x1 + 1) + field_.x1,
        scaled(world.y, field_.y2 - field_.y1 + 1, area.y2 - area.y1 + 1) + field_.y1
    };
}

std::array<double, 2> MatchCamera::shown_map_middle() const {
    const auto& game = state_.game;
    const double x = static_cast<double>(game.screen_div_x) / 2.0;
    const double z = static_cast<double>(game.screen_div_y) / 2.0;
    if (turned_camera_) {
        const auto shown = oa::app::flat_point_shown(turned_camera_->projection, x, z);
        return {shown[0] + screen_.x1, shown[1] + screen_.y1};
    }
    // The card draws the view from above at its zoom; Software draws it whole
    // and scales it into the field. Both move it by the margin past the map.
    const oa::app::PastEdgeMargin margin = past_margin();
    if (places_points())
        return {
            (x - game.view_x + beside_.x) * static_cast<double>(zoom()) + screen_.x1 +
                margin.across(),
            (z - game.view_y + beside_.y) * static_cast<double>(zoom()) + screen_.y1 + margin.down()
        };
    const auto& area = state_.play_area;
    const auto scaled = [](double at, int32_t shown, int32_t drawn) {
        return at * static_cast<double>(shown) / static_cast<double>(drawn);
    };
    return {
        scaled(x - game.view_x, field_.x2 - field_.x1 + 1, area.x2 - area.x1 + 1) + field_.x1 +
            margin.across(),
        scaled(z - game.view_y, field_.y2 - field_.y1 + 1, area.y2 - area.y1 + 1) + field_.y1 +
            margin.down()
    };
}

bool MatchCamera::came_to_rest() noexcept {
    const float now = camera_.zoom();
    const auto& state = camera_.state();
    const auto shown = turned() ? state.pose : oa::app::renderer_live_camera::State{};
    if (now != state.zoom_target || state.dragging ||
        (now == pictured_zoom_ && shown.yaw_degrees == pictured_pose_.yaw_degrees &&
         shown.pitch_degrees == pictured_pose_.pitch_degrees))
        return false;
    pictured_zoom_ = now;
    pictured_pose_ = shown;
    return true;
}

bool MatchCamera::places_points() const noexcept {
    return turned_camera_.has_value() || (zoomed() && state_.picture != nullptr);
}

std::optional<CardAim> MatchCamera::card_aim() const {
    if (!places_points())
        return std::nullopt;
    const auto& reach = drawn_area(state_);
    return CardAim{
        .zoom = zoom(),
        .reach =
            {reach.x1 - screen_.x1,
             reach.y1 - screen_.y1,
             reach.x2 - screen_.x1,
             reach.y2 - screen_.y1},
        .size = {screen_.x2 - screen_.x1 + 1, screen_.y2 - screen_.y1 + 1},
        .beside = beside_
    };
}

bool MatchCamera::at_drawn() const {
    if (!turned_drawn_)
        return false;
    const auto& pose = camera_.pose();
    const auto& last = *turned_drawn_;
    return pose.yaw_degrees == last.pose.yaw_degrees &&
           pose.pitch_degrees == last.pose.pitch_degrees && camera_.view_place() == last.corner &&
           camera_.zoom() == last.zoom;
}

bool MatchCamera::keep_turned() {
    const bool moved = !at_drawn();
    turned_drawn_ = TurnedPlace{camera_.pose(), camera_.view_place(), camera_.zoom()};
    return moved;
}

bool MatchCamera::return_to_drawn() {
    if (!turned_drawn_ || at_drawn())
        return false;
    const auto& last = *turned_drawn_;
    auto& state = camera_.state();
    state.pose = last.pose;
    state.zoom = state.zoom_target = last.zoom;
    camera_.place_as_given(last.corner[0], last.corner[1]);
    fit();
    return true;
}

void MatchCamera::turn_for_check() {
    if (turned())
        return;
    std::ignore = camera_.turn_to(check_yaw, check_pitch);
    fit();
}

bool MatchCamera::turn_for_check(float yaw_degrees, float pitch_degrees, float zoom) {
    const auto limits = camera_.zoom_limits();
    auto& state = camera_.state();
    state.zoom = state.zoom_target = std::clamp(zoom, limits[0], limits[1]);
    const bool turns = camera_.turn_to(yaw_degrees, pitch_degrees);
    fit();
    return turns;
}

std::optional<oa::app::GroundPoint> MatchCamera::pick(float x, float y) const {
    return camera_.pick(x, y);
}

std::array<int32_t, 2> MatchCamera::shown_corner_inset() const {
    if (!turned())
        return {};
    const int32_t width = screen_.x2 - screen_.x1 + 1;
    const int32_t height = screen_.y2 - screen_.y1 + 1;
    return {
        width / 2 - oa::app::visible_map_pixels(width, zoom()) / 2,
        height / 2 - oa::app::visible_map_pixels(height, zoom()) / 2
    };
}

void MatchCamera::set_position(int32_t x, int32_t z) {
    clear_chase();
    const auto inset = shown_corner_inset();
    camera_.set_position(x + inset[0], z + inset[1], 0);
    fit();
}

void MatchCamera::move_by(int32_t x, int32_t z) {
    const auto from = camera_.view_camera();
    clear_chase();
    camera_.set_position(from[0] + x, from[1] + z, 0);
    fit();
}

void MatchCamera::centre_on(int32_t x, int32_t z) {
    camera_.centre_on(x, z);
    fit();
}

void MatchCamera::set_turned_drawable(bool drawable) {
    turned_drawable_ = drawable;
    camera_.use_renderer(
        {.turned_drawable = drawable, .furthest_zoom = furthest_zoom(state_, screen_)}
    );
}

void MatchCamera::refuse_turn() {
    camera_.refuse_turn();
}

std::optional<oa::app::GroundPoint> MatchCamera::followed_point() const {
    if (!chase_active_)
        return std::nullopt;
    const int32_t width = screen_.x2 - screen_.x1 + 1;
    const int32_t height = screen_.y2 - screen_.y1 + 1;
    const auto inset = shown_corner_inset();
    const int32_t centre_x =
        chase_glided_x_ + inset[0] + oa::app::visible_map_pixels(width, camera_.zoom()) / 2;
    const int32_t centre_z =
        chase_glided_z_ + inset[1] + oa::app::visible_map_pixels(height, camera_.zoom()) / 2;
    return oa::app::GroundPoint{centre_x << 16, 0, centre_z << 16};
}

std::array<int32_t, 2> MatchCamera::shake_offset() const {
    if (!chase_active_)
        return {};
    return {chase_shake_x_, chase_shake_z_};
}

void MatchCamera::clear_chase() noexcept {
    chase_active_ = false;
    chase_shake_x_ = 0;
    chase_shake_z_ = 0;
}

void MatchCamera::note_chase(int32_t before_x, int32_t before_z) {
    const auto& game = state_.game;
    chase_glided_x_ =
        oa::base::geometry::glide_axis(before_x, game.view_target_x, OA_KINGDOMS_VIEW_LIMIT);
    chase_glided_z_ =
        oa::base::geometry::glide_axis(before_z, game.view_target_y, OA_KINGDOMS_VIEW_LIMIT);
    chase_shake_x_ = game.view_x - chase_glided_x_;
    chase_shake_z_ = game.view_y - chase_glided_z_;
    chase_active_ = game.view_hold != 0 || game.focus_unit != 0 || game.focus_object != 0 ||
                    game.view_x != game.view_target_x || game.view_y != game.view_target_y ||
                    chase_shake_x_ != 0 || chase_shake_z_ != 0;
}

uint64_t MatchCamera::frame_time() {
    // Recorded input steps by frames, so its pan covers the same ground each time.
    constexpr uint64_t frame_ns = 1'000'000'000 / 30;
    if (!state_.display_clock)
        return ++frames_ * frame_ns;
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch()
    )
                                     .count());
}

void MatchCamera::fit() {
    const float current = camera_.zoom();
    const bool now_turned = camera_.turned();
    auto& game = state_.game;
    const auto map_columns = static_cast<int32_t>(game.screen_div_x);
    const auto map_rows = static_cast<int32_t>(game.screen_div_y);
    // A window can be a little taller than its map at the map's own scale.
    const bool begins = !std::exchange(fitted_, true) && (screen_.x2 - screen_.x1 >= map_columns ||
                                                          screen_.y2 - screen_.y1 >= map_rows);
    if (current == shown_zoom_ && now_turned == was_turned_ && !begins &&
        !std::exchange(refit_, false))
        return;
    shown_zoom_ = current;
    was_turned_ = now_turned;
    const int32_t full_width = screen_.x2 - screen_.x1 + 1;
    const int32_t full_height = screen_.y2 - screen_.y1 + 1;
    const int32_t shown_columns =
        now_turned ? full_width : oa::app::visible_map_pixels(full_width, current);
    const int32_t shown_rows =
        now_turned ? full_height : oa::app::visible_map_pixels(full_height, current);
    // The battle's view never leaves the map, whose ground, plots, shroud and
    // sounds are read for all of it. What the battlefield shows past the map's
    // edges is black, as much on each side.
    const int32_t columns = now_turned ? full_width : std::min(shown_columns, map_columns);
    const int32_t rows = now_turned ? full_height : std::min(shown_rows, map_rows);
    beside_ = {(shown_columns - columns) / 2, (shown_rows - rows) / 2};
    const auto scaled = [current](int32_t pixels, int32_t most) {
        return std::clamp(
            static_cast<int32_t>(std::lround(static_cast<float>(pixels) * current)), 1, most
        );
    };
    field_ = screen_;
    if (columns < shown_columns) {
        field_.x1 += static_cast<int32_t>(std::lround(static_cast<float>(beside_.x) * current));
        field_.x2 = field_.x1 + scaled(columns, screen_.x2 - field_.x1 + 1) - 1;
    }
    if (rows < shown_rows) {
        field_.y1 += static_cast<int32_t>(std::lround(static_cast<float>(beside_.y) * current));
        field_.y2 = field_.y1 + scaled(rows, screen_.y2 - field_.y1 + 1) - 1;
    }
    const std::array before{std::bit_cast<int32_t>(game.map_x), std::bit_cast<int32_t>(game.map_y)};
    ui::hud::set_hud_bounds(
        game,
        state_.play_area,
        static_cast<uint32_t>(columns + panel_columns),
        static_cast<uint32_t>(rows + panel_rows)
    );
    // A turned picture is as wide as the battlefield, and the view under it as the map.
    const std::array now{std::min(columns, map_columns), std::min(rows, map_rows)};
    game.map_x = std::bit_cast<float>(now[0]);
    game.map_y = std::bit_cast<float>(now[1]);
    // A zoomed edge can cut a map section, which the lists must still hold.
    const auto whole = [&](int32_t pixels) {
        constexpr int32_t section = 32;
        return zoomed() ? (pixels + section - 1) / section * section : pixels;
    };
    set_sort_storage(game, state_.terrain, whole(columns), whole(rows));
    auto& panel = state_.battle_map->blink.panel;
    const auto box = ui::hud::radar_camera_box(game, panel);
    panel.camera_width = box.width;
    panel.camera_height = box.height;
    // The card draws a zoomed view. For the others Software draws it whole and
    // scales it.
    if (zoomed() && state_.picture != nullptr &&
        state_.picture->renderer() != oa::ui::engine_settings::Renderer::full_3d)
        state_.picture = nullptr;
    // The match held the view it was last given by the size it showed before.
    if (now != before)
        camera_.tell_view();
}

bool MatchCamera::zoomed() const {
    return !camera_.turned() && (camera_.zoom() != 1.0F || beside_.x != 0 || beside_.y != 0);
}

void MatchCamera::report_pose() {
    const auto& pose = camera_.pose();
    const auto& area = screen_;
    const int32_t width = area.x2 - area.x1 + 1;
    const int32_t height = area.y2 - area.y1 + 1;
    const auto centre_x =
        camera_.view_camera()[0] + oa::app::visible_map_pixels(width, camera_.zoom()) / 2;
    const auto centre_z =
        camera_.view_camera()[1] + oa::app::visible_map_pixels(height, camera_.zoom()) / 2;
    const int32_t focus_x = state_.game.view_x + width / 2 - centre_x;
    const int32_t focus_z = state_.game.view_y + height / 2 - centre_z;
    *state_.report << "Camera yaw " << pose.yaw_degrees << " pitch " << pose.pitch_degrees
                   << " zoom " << camera_.zoom() << " unlocked " << (pose.unlocked ? 1 : 0)
                   << " focus " << focus_x << ',' << focus_z << ".\n";
}

keys::InputEvent chord_event(BattleKeyboard& keyboard, const MenuEvent& event) {
    const bool control = keyboard.held(control_key);
    keys::InputEvent input{};
    input.scancode = event.scancode;
    input.key_code = static_cast<uint32_t>(event.key);
    if (event.middle)
        input.button = 3;
    else if (event.right)
        input.button = 2;
    else
        input.button = 1;
    if (event.notches > 0.0F)
        input.wheel_y = 1;
    else if (event.notches < 0.0F)
        input.wheel_y = -1;
    const bool alt = event.system || keyboard.alt_down();
    const bool shift = keyboard.held(shift_key) || event.shift;
    if (alt)
        input.modifiers = static_cast<uint8_t>(input.modifiers | keys::Modifier::alt);
    if (shift)
        input.modifiers = static_cast<uint8_t>(input.modifiers | keys::Modifier::shift);
    if (control)
        input.modifiers = static_cast<uint8_t>(input.modifiers | keys::Modifier::ctrl);
    if (event.primary && !control)
        input.modifiers = static_cast<uint8_t>(input.modifiers | keys::Modifier::meta);
    return input;
}

std::string_view MatchCamera::matched_action(const MenuEvent& event) const {
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::press && event.kind != Kind::key && event.kind != Kind::wheel)
        return {};
    keys::InputEvent input = chord_event(*state_.walk_state.keyboard, event);
    if (event.kind == Kind::wheel)
        input.kind = keys::InputKind::wheel;
    else if (event.kind == Kind::press)
        input.kind = keys::InputKind::button;
    else
        input.kind = keys::InputKind::key;
    input.down = event.kind == Kind::key || event.kind == Kind::press;
    const auto& bindings = state_.battle_keys.bindings();
    const auto& map = state_.battle_keys.keyboard();
    const auto open = key_contexts(state_);
    std::string_view best{};
    int best_rank = -1;
    bool best_exact = false;
    // The player's layout gives this very key to an action the camera does not read.
    bool elsewhere = false;
    for (const auto& bound : bindings.actions) {
        const bool of_camera = camera_reads(bound.id);
        const bool live =
            (bound.contexts & open.active) != 0 && (bound.when & ~open.conditions) == 0;
        for (const auto& chord : bound.chords) {
            const auto quality = keys::match_bound(chord, input, map, platform_);
            if (quality == keys::Match::none)
                continue;
            const bool exact = quality == keys::Match::exact;
            if (!of_camera) {
                elsewhere =
                    elsewhere || (exact && live && event.kind == Kind::key &&
                                  chord.step != keys::Step::base && chord.step != keys::Step::game);
                continue;
            }
            const int rank = keys::rank(chord.chord);
            if (rank > best_rank) {
                best_rank = rank;
                best_exact = exact;
                // The battle's keys own the ids until the player chooses again.
                best = bound.id;
            }
        }
    }
    // An exact key comes before one held with a modifier more, as the dispatcher has it.
    return elsewhere && !best_exact ? std::string_view{} : best;
}

void MatchCamera::step() {
    const auto& game = state_.game;
    const int32_t view_x = game.view_x;
    const int32_t view_y = game.view_y;
    oa::app::CameraFrame frame{.time_ns = frame_time()};
    const auto pans = [&](std::string_view action) {
        return state_.battle_keys.key_held(action, *state_.walk_state.keyboard);
    };
    frame.pan_x =
        oa::app::CameraFrame::scroll_direction(pans("camera.pan-left"), pans("camera.pan-right"));
    frame.pan_z =
        oa::app::CameraFrame::scroll_direction(pans("camera.pan-up"), pans("camera.pan-down"));
    frame.pointer_x = pointer_x_;
    frame.pointer_y = pointer_y_;
    frame.frame_width = state_.window_width;
    frame.frame_height = state_.window_height;
    frame.edge_depth = 1;
    if (state_.pointer_seen && state_.pointer_focused) {
        const auto& sample = state_.pointer.sample;
        if (sample.x >= 0 && sample.x < state_.window_width && sample.y >= 0 &&
            sample.y < state_.window_height)
            frame.edge_point =
                std::array<float, 2>{static_cast<float>(sample.x), static_cast<float>(sample.y)};
    }
    // The view stands still behind every box over the battle, the typed line too: it has the
    // arrow keys.
    const bool still = covered();
    if (still)
        camera_.end_middle_pan();
    camera_.ease_zoom(frame);
    fit();
    const bool may_scroll = state_.battle_controls && !still && scroll_allowed(state_);
    if (may_scroll) {
        std::ignore = camera_.scroll(frame);
    } else {
        // Keep the scroll's clock primed, so the first allowed frame moves a full step.
        oa::app::CameraFrame cleared = frame;
        cleared.pan_x = 0;
        cleared.pan_z = 0;
        cleared.edge_point.reset();
        cleared.pointer_x = camera_.state().middle_pan.anchor_x;
        cleared.pointer_y = camera_.state().middle_pan.anchor_y;
        std::ignore = camera_.scroll(cleared);
    }
    fit();
    camera_.follow();
    fit();
    (void)camera_.settle(false, false, false);
    // A zoom under way is named once, where it arrives.
    if (camera_.zoom() != camera_.state().zoom_target)
        return;
    if (view_x != game.view_x || view_y != game.view_y || told_zoom_ != shown_zoom_)
        *state_.report << "Camera view " << game.view_x << ',' << game.view_y << " zoom "
                       << shown_zoom_ << " at tick " << game.sim_tick << ".\n";
    told_zoom_ = shown_zoom_;
}

bool MatchCamera::covered() const {
    return state_.pause_covered || front_battle_box(state_) != BattleBox::none;
}

void MatchCamera::drag_by(float dx, float dy) {
    if (!state_.battle_controls || covered() || !scroll_allowed(state_))
        return;
    const auto& game = state_.game;
    const int32_t view_x = game.view_x;
    const int32_t view_y = game.view_y;
    clear_chase();
    // The ground goes with the fingers, so the view goes the other way.
    camera_.scroll_by(-static_cast<double>(dx), -static_cast<double>(dy));
    fit();
    if (view_x != game.view_x || view_y != game.view_y)
        *state_.report << "Fingers moved the view to " << game.view_x << ',' << game.view_y
                       << ".\n";
}

void MatchCamera::pinch(float factor, float x, float y) {
    if (!state_.battle_controls || covered() || !scroll_allowed(state_))
        return;
    camera_.zoom_about(factor, x, y);
    fit();
}

bool MatchCamera::take(const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    const PanReport pan_report{*this, panning()};
    // Build the chord event the shared camera takes.
    keys::InputEvent input = chord_event(*state_.walk_state.keyboard, event);
    oa::app::CameraPointer pointer{
        .x = static_cast<float>(event.x),
        .y = static_cast<float>(event.y),
        .wheel = event.notches,
    };
    if (focused_ && !event.focused) {
        oa::app::CameraPointer lost;
        lost.focus_lost = true;
        std::ignore = camera_.take_drag(nullptr, lost);
        std::ignore = camera_.take_middle_pan(nullptr, lost, false);
        state_.battle_keys.release();
    }
    focused_ = event.focused;
    // Photo mode shows the battlefield alone, whatever stood over it.
    const bool uncovered =
        state_.photo ||
        (!state_.network_box() && !state_.unit_info && !state_.battle_map->expanded &&
         !on_battle_radar(nullptr, *state_.battle_map, event.x, event.y));
    const bool field = uncovered && event.x >= screen_.x1 && event.x <= screen_.x2 &&
                       event.y >= screen_.y1 && event.y <= screen_.y2;
    const std::string_view action = matched_action(event);
    switch (event.kind) {
    case Kind::move:
        pointer.moved = true;
        pointer.dx = pointer.x - std::exchange(pointer_x_, pointer.x);
        pointer.dy = pointer.y - std::exchange(pointer_y_, pointer.y);
        camera_.move_pointer(pointer.x, pointer.y);
        if (camera_.take_drag(nullptr, pointer)) {
            report_pose();
            fit();
            return true;
        }
        return camera_.take_middle_pan(nullptr, pointer, field);
    case Kind::press:
    case Kind::release: {
        pointer_x_ = pointer.x;
        pointer_y_ = pointer.y;
        input.kind = keys::InputKind::button;
        input.down = event.kind == Kind::press;
        // The refusal at the press is Kingdoms': the shared camera stays silent.
        if (event.kind == Kind::press && action == "pointer.camera-orbit" && state_.picture &&
            !turned_drawable_) {
            if (!std::exchange(told_refusal_, true))
                *state_.report << present::live::refused_message << '\n';
            return true;
        }
        if (camera_.take_drag(&input, pointer)) {
            fit();
            return true;
        }
        return camera_.take_middle_pan(&input, pointer, field);
    }
    case Kind::wheel: {
        input.kind = keys::InputKind::wheel;
        pointer_x_ = pointer.x;
        pointer_y_ = pointer.y;
        if (camera_.take_middle_pan(&input, pointer, field))
            return true;
        if (camera_.take_drag(&input, pointer)) {
            report_pose();
            fit();
            return true;
        }
        if (megamap_wheel(state_, event.notches, event.x, event.y, field))
            return true;
        if (turned())
            return true;
        if (field)
            std::ignore = camera_.take_wheel(input, pointer);
        return true;
    }
    case Kind::battle_menu:
        input.kind = keys::InputKind::key;
        input.down = true;
        [[fallthrough]];
    case Kind::key: {
        input.kind = keys::InputKind::key;
        input.down = true;
        if (camera_.take_middle_pan(&input, pointer, field))
            return true;
        if (action.empty())
            return false;
        const bool key_action = action == "camera.zoom-in-key" || action == "camera.zoom-out-key" ||
                                action == "camera.zoom-reset" || action == "camera.classic-view" ||
                                action == "camera.unlocked" || action == "camera.next-report" ||
                                action.starts_with("camera.bookmark-");
        if (!key_action)
            return false;
        // A keys.tdf claim for the classic and unlocked chords is Kingdoms' to name.
        if ((action == "camera.classic-view" || action == "camera.unlocked")) {
            if (const auto* row = claiming_row(state_, input)) {
                *state_.report << "Keys binding keeps " << row->code << ": " << row->text << ".\n";
                return false;
            }
        }
        const bool taken = camera_.take_action(action, &input);
        if (taken) {
            const bool unlocked = camera_.state().settings.unlocked_camera;
            if (unlocked != settings_.unlocked_camera) {
                settings_.unlocked_camera = unlocked;
                keep_unlocked_(unlocked);
            }
            if (action == "camera.classic-view")
                *state_.report << "Reset view: classic projection.\n";
            report_pose();
            fit();
        }
        return taken;
    }
    default:
        return false;
    }
}

bool MatchCamera::map_pointer() {
    auto& game = state_.game;
    const int32_t x = game.mouse_x;
    const int32_t y = game.mouse_y;
    const oa::app::PastEdgeMargin margin = past_margin();
    if ((!zoomed() && !margin.any()) || native_pointer_ || state_.battle_map->expanded)
        return false;
    // A drag begun on the playfield keeps the map's scale past its edge.
    constexpr uint32_t drag_held = 8;
    if (!(game.command_flags & drag_held) &&
        (!(x >= screen_.x1 && x <= screen_.x2 && y >= screen_.y1 && y <= screen_.y2) ||
         on_battle_radar(nullptr, *state_.battle_map, x, y)))
        return false;
    native_pointer_.emplace(x, y);
    const auto& area = state_.play_area;
    // The ground is drawn moved by the margin past the map. Beside the map the
    // pointer is at the map's nearest edge.
    const auto over = [](int32_t at, int32_t moved, int32_t beside, int32_t low, int32_t high) {
        return moved != 0 || beside != 0 ? std::clamp(at - moved, low, high) : at;
    };
    const int32_t over_x = over(x, margin.across(), beside_.x, field_.x1, field_.x2);
    const int32_t over_y = over(y, margin.down(), beside_.y, field_.y1, field_.y2);
    game.mouse_x =
        area.x1 + (over_x - field_.x1) * (area.x2 - area.x1 + 1) / (field_.x2 - field_.x1 + 1);
    game.mouse_y =
        area.y1 + (over_y - field_.y1) * (area.y2 - area.y1 + 1) / (field_.y2 - field_.y1 + 1);
    return true;
}

void MatchCamera::release_pointer() {
    if (!native_pointer_)
        return;
    state_.game.mouse_x = native_pointer_->first;
    state_.game.mouse_y = native_pointer_->second;
    native_pointer_.reset();
}

void MatchCamera::note_asked_view(int32_t x, int32_t y) noexcept {
    asked_view_ = {x, y};
    held_view_ = {state_.game.view_x, state_.game.view_y};
}

void MatchCamera::apply_battle_settings(const choices::EngineSettings& settings) {
    settings_ = settings;
    camera_.configure(settings_);
    state_.megamap.wheel_zooms = settings_.wheel_zoom;
}

oa::app::PastEdgeMargin MatchCamera::past_margin() const {
    const auto& game = state_.game;
    if (turned() || settings_.view_past_map_edge == choices::ViewPastMapEdge::off ||
        held_view_ != std::array<int32_t, 2>{game.view_x, game.view_y})
        return {};
    // A view wider than the map draws it that much in from the view's edge.
    return oa::app::past_edge_margin(
        asked_view_[0], asked_view_[1], game.view_x - beside_.x, game.view_y - beside_.y, zoom()
    );
}

void MatchCamera::show_on(const present::core::PictureRect& area) {
    screen_ = area;
    refit_ = true;
    fit();
}

void MatchCamera::begin_world() {
    auto& software = *state_.software;
    const oa::app::PastEdgeMargin margin = past_margin();
    software.past = margin;
    if (!zoomed() && !margin.any())
        return;
    if (state_.picture != nullptr) {
        // The card draws the zoom. The pointer alone is at the map's scale.
        if (map_pointer())
            software.world_drawn = [](void* owner) { setup_of(owner).camera->release_pointer(); };
        return;
    }
    const auto& area = state_.play_area;
    const auto size = world_frame_size(area);
    if (!world_ || world_->width() != size.x || world_->height() != size.y)
        world_.emplace(size.x, size.y);
    std::swap(software.frame, *world_);
    software.world_drawn = [](void* owner) { setup_of(owner).camera->finish_world(); };
    std::ignore = map_pointer();
}

/// Shifts a picture already on the screen by the black margin, in screen pixels.
///
/// The world was scaled into the battlefield first. Scaling into a shorter
/// rectangle would squash that margin into the ground. The uncovered side is black.
void shift_screen_margin(
    present::surface::Frame& screen,
    const present::core::PictureRect& area,
    const oa::app::PastEdgeMargin& margin
) {
    const int32_t width = area.x2 - area.x1 + 1;
    const int32_t height = area.y2 - area.y1 + 1;
    if (width <= 0 || height <= 0 || !margin.any())
        return;
    std::vector<uint16_t> copy(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int32_t y = 0; y < height; ++y) {
        const uint16_t* from =
            screen.pixels() + static_cast<std::ptrdiff_t>(area.y1 + y) * screen.stride() + area.x1;
        std::copy_n(
            from,
            static_cast<std::size_t>(width),
            copy.begin() + static_cast<std::ptrdiff_t>(y) * width
        );
    }
    for (int32_t y = 0; y < height; ++y) {
        uint16_t* to =
            screen.pixels() + static_cast<std::ptrdiff_t>(area.y1 + y) * screen.stride() + area.x1;
        const int32_t from_y = y - margin.down();
        for (int32_t x = 0; x < width; ++x) {
            const int32_t from_x = x - margin.across();
            const bool covered = from_y >= 0 && from_x >= 0 && from_x < width && from_y < height;
            to[x] = covered
                        ? copy
                              [static_cast<std::size_t>(from_y) * static_cast<std::size_t>(width) +
                               static_cast<std::size_t>(from_x)]
                        : uint16_t{};
        }
    }
}

/// Copies the world into the screen, shifted so the part past the map is black.
void blit_past_edge(
    const present::surface::Frame& world,
    present::surface::Frame& screen,
    const present::core::PictureRect& area,
    const oa::app::PastEdgeMargin& margin
) {
    const int32_t width = area.x2 - area.x1 + 1;
    const int32_t height = area.y2 - area.y1 + 1;
    for (int32_t y = 0; y < height; ++y) {
        uint16_t* to =
            screen.pixels() + static_cast<std::ptrdiff_t>(area.y1 + y) * screen.stride() + area.x1;
        const int32_t from_y = y - margin.down();
        const bool row = from_y >= 0 && from_y < world.height() && from_y < height;
        const uint16_t* from =
            row ? world.pixels() + static_cast<std::ptrdiff_t>(from_y) * world.stride() : nullptr;
        for (int32_t x = 0; x < width; ++x) {
            const int32_t from_x = x - margin.across();
            const bool column = row && from_x >= 0 && from_x < world.width() && from_x < width;
            to[x] = column ? from[from_x] : uint16_t{};
        }
    }
}

void MatchCamera::finish_world() {
    release_pointer();
    auto& software = *state_.software;
    std::swap(software.frame, *world_);
    const auto& area = state_.play_area;
    const oa::app::PastEdgeMargin margin = past_margin();
    if (beside_.x != 0 || beside_.y != 0 || margin.any())
        for (int32_t y = screen_.y1; y <= screen_.y2; ++y)
            std::fill_n(
                software.frame.pixels() + static_cast<std::ptrdiff_t>(y) * software.frame.stride() +
                    screen_.x1,
                screen_.x2 - screen_.x1 + 1,
                uint16_t{}
            );
    if (margin.any() && !zoomed())
        blit_past_edge(*world_, software.frame, area, margin);
    else {
        scale_world(*world_, area.x2 - area.x1 + 1, area.y2 - area.y1 + 1, software.frame, field_);
        // The same screen-pixel margin as the unzoomed view. The ground was
        // scaled into the battlefield; the black side is a shift, not a squash.
        if (margin.any())
            shift_screen_margin(software.frame, screen_, margin);
    }
    auto& view = state_.battle;
    view.display.width = software.frame.width();
    view.display.height = software.frame.height();
    view.overlay.screen_height = software.frame.height();
}

CameraStand MatchCamera::stand() const {
    const auto& state = camera_.state();
    return {screen_, state.pose, camera_.view_place(), state.zoom, state.zoom_target};
}

void MatchCamera::take_stand(const CameraStand& stand) {
    camera_.end_middle_pan();
    clear_chase();
    screen_ = stand.area;
    refit_ = true;
    auto& state = camera_.state();
    camera_.restore_turn(stand.pose);
    state.zoom = stand.zoom;
    state.zoom_target = stand.zoom_target;
    camera_.use_renderer(
        {.turned_drawable = turned_drawable_, .furthest_zoom = furthest_zoom(state_, screen_)}
    );
    camera_.place_as_given(stand.corner[0], stand.corner[1]);
    fit();
    camera_.place_as_given(stand.corner[0], stand.corner[1]);
    (void)camera_.settle(false, false, false);
}

void MatchCamera::step_alone(uint64_t time_ns, int32_t pan_x, int32_t pan_z) {
    const oa::app::CameraFrame frame{
        .time_ns = time_ns,
        .pan_x = pan_x,
        .pan_z = pan_z,
        .pointer_x = pointer_x_,
        .pointer_y = pointer_y_,
        .frame_width = screen_.x2 + 1,
        .frame_height = screen_.y2 + 1
    };
    camera_.ease_zoom(frame);
    fit();
    std::ignore = camera_.scroll(frame);
    fit();
    (void)camera_.settle(false, false, false);
}

void MatchCamera::drag_picture(float x, float z) {
    camera_.scroll_by(-static_cast<double>(x), -static_cast<double>(z));
    fit();
}

void MatchCamera::ease_to(float zoom) {
    camera_.ease_zoom_to(zoom);
}

void MatchCamera::zoom_by(float steps) {
    camera_.zoom_by_steps(steps);
}

void MatchCamera::pinch_picture(float factor, float x, float y) {
    camera_.zoom_about(factor, x, y);
    fit();
}

bool MatchCamera::turn_by(float yaw, float pitch) {
    if (!turned_drawable_)
        return false;
    camera_.turn_by(yaw, pitch);
    fit();
    return true;
}

bool MatchCamera::pressed_for(const MenuEvent& event, std::string_view action) const {
    keys::InputEvent input = chord_event(*state_.walk_state.keyboard, event);
    input.kind = keys::InputKind::button;
    input.down = true;
    const auto& map = state_.battle_keys.keyboard();
    return std::ranges::any_of(state_.battle_keys.bindings().actions, [&](const auto& bound) {
        return bound.id == action && std::ranges::any_of(bound.chords, [&](const auto& chord) {
                   return keys::match_bound(chord, input, map, platform_) != keys::Match::none;
               });
    });
}

void MatchCamera::straighten() {
    camera_.show_classic();
    fit();
}

std::array<int32_t, 4>
MatchCamera::place_of(int32_t x, int32_t z, int32_t width, int32_t height) const {
    const auto corner = camera_.view_place();
    const auto scaled = [this](double pixels) {
        return static_cast<int32_t>(std::lround(pixels * static_cast<double>(zoom())));
    };
    return {
        screen_.x1 + scaled(x - corner[0]),
        screen_.y1 + scaled(z - corner[1]),
        scaled(width),
        scaled(height)
    };
}

std::array<int32_t, 2> MatchCamera::map_at(float x, float y) const {
    const auto corner = camera_.view_place();
    const auto map = [this](float pixel, int32_t edge, double from, uint32_t end) {
        const double at = from + (static_cast<double>(pixel) - edge) / static_cast<double>(zoom());
        return std::clamp(
            static_cast<int32_t>(std::floor(at)), 0, std::max(static_cast<int32_t>(end) - 1, 0)
        );
    };
    return {
        map(x, screen_.x1, corner[0], state_.game.screen_div_x),
        map(y, screen_.y1, corner[1], state_.game.screen_div_y)
    };
}

MapPointer::MapPointer(Setup& state) {
    if (state.camera && state.camera->map_pointer())
        camera_ = state.camera.get();
}

MapPointer::~MapPointer() {
    if (camera_ != nullptr)
        camera_->release_pointer();
}

bool take_camera_input(Setup& state, const MenuEvent& event) {
    if (state.camera) {
        if (state.camera->take(event))
            return true;
    }
    return event.kind == MenuEvent::Kind::wheel;
}

present::core::PicturePoint world_frame_size(const present::core::PictureRect& area) {
    return {(area.x2 - area.x1 + 1) + panel_columns, (area.y2 - area.y1 + 1) + panel_rows};
}

const present::core::PictureRect& battle_screen_area(const Setup& state) {
    return state.camera ? state.camera->screen_area() : state.play_area;
}

const present::core::PictureRect& battle_pointer_area(const Setup& state) {
    return battle_pointer_mapped(state) ? state.play_area : battle_screen_area(state);
}

bool battle_pointer_mapped(const Setup& state) {
    return state.camera && state.camera->pointer_mapped();
}

} // namespace match_calls

bool battle_camera_ready(const LiveBattle& battle) {
    return battle.state && battle.state->camera;
}

void read_battle_keys(LiveBattle& battle, const AssetStore& store) {
    ui::console::tdf_load_keys(battle.state->keys, store);
}

void set_battle_camera(
    LiveBattle& battle,
    const CameraChoices& choices,
    const oa::ui::game_switch::GameServices& services
) {
    if (battle.ground)
        battle.ground->supersample =
            oa::app::render_policy::supersample_factor(choices.settings.anti_aliasing);
    if (!battle.state || !battle.state->battle_map || !battle.state->software)
        return;
    auto& state = *battle.state;
    const bool fresh = !state.camera;
    state.group_keys_centre = choices.settings.group_keys_centre;
    state.show_keys_on_buttons = choices.settings.show_keys_on_buttons;
    state.build_cards = choices.settings.build_cards;
    state.double_click_selects = choices.settings.double_click_selects;
    state.hud_scaling = choices.settings.hud_scaling;
    state.window_edge = choices.settings.window_edge;
    state.edge_stickiness = choices.settings.edge_stickiness;
    state.focus_lost = choices.settings.focus_lost;
    // The new camera copies the battlefield, so the panels' scale is applied first.
    adopt_hud_scale(state);
    if (fresh)
        state.camera = std::make_unique<MatchCamera>(state, [&services](bool on) {
            oa::app::shell::change_setting(services, [on](auto& chosen) {
                chosen.unlocked_camera = on;
            });
        });
    state.camera->choose(choices);
    if (fresh)
        state.camera->start_battle();
    for (const auto& line : choices.keys.log)
        *state.report << "Keys: " << line << ".\n";
}

} // namespace oa::kingdoms::app
