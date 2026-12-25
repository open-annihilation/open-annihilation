// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar interaction, zoom, camera panning and move/patrol orders.
#include "oa/app/runtime.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/base/rand15.hpp"
#include "oa_layer.hpp"
#include "oa/app/far_view.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/core/map_plot.h"
#include "engine_settings_state.hpp"
#include "match_models.hpp"
#include "renderer_live_camera.hpp"
#include "ta_camera_adapter.hpp"
#include "unit_detail_transition.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/sim/selection.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/model/rgb_bridge.hpp"
#include "oa/present/scene_grid.hpp"
#include "oa/present/world_renderer/world_camera.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::app {

namespace {

static_assert(
    kRenderedUnitsMemoryShare == oa::present::model::bridge_memory_share &&
        kRenderedUnitsUnknownBudget == oa::present::model::bridge_unknown_budget &&
        kRenderedUnitsAddressCap == oa::present::model::bridge_address_cap,
    "the model budget's share, unknown budget and address cap are the bridge's"
);

/// A budget forced for this process, ahead of the environment and the machine.
std::optional<uint64_t>& rendered_units_budget_force() noexcept {
    static std::optional<uint64_t> forced;
    return forced;
}

// OA_RENDERED_UNITS_BUDGET, a number of bytes, or nothing when it is unset
// or not a number. Read once; a failure to read it leaves the machine's budget.
// A budget forced for this process replaces both.
std::optional<uint64_t> rendered_units_budget_override() noexcept {
    if (rendered_units_budget_force().has_value())
        return rendered_units_budget_force();
    static const std::optional<uint64_t> parsed = []() noexcept -> std::optional<uint64_t> {
        try {
            const std::optional<std::string> text =
                oa::platform::environment_value("OA_RENDERED_UNITS_BUDGET");
            if (!text || text->empty())
                return std::nullopt;
            uint64_t value = 0;
            for (const unsigned char digit : *text) {
                if (digit < '0' || digit > '9')
                    return std::nullopt;
                const auto next = static_cast<uint64_t>(digit - '0');
                if (value > (std::numeric_limits<uint64_t>::max() - next) / 10)
                    return std::nullopt;
                value = value * 10 + next;
            }
            return value;
        } catch (...) {
            return std::nullopt;
        }
    }();
    return parsed;
}

#ifdef SDL_PLATFORM_MACOS
/// Returns the point of the match's screen that a pointer past a full-screen
/// window's edge touches (read_full_screen_pointer), in the layout's pixels,
/// mapped as a pointer event at that point of the window is.
///
/// @param window the game's window
/// @param renderer the window's renderer
/// @param width the layout's width in pixels
/// @param height the layout's height in pixels
/// @return the point, on the layout's last row or column past an edge;
///         none where read_full_screen_pointer gives none, or where SDL
///         cannot map the point into the frame
std::optional<SDL_FPoint>
full_screen_edge_point(SDL_Window* window, SDL_Renderer* renderer, int32_t width, int32_t height) {
    if (renderer == nullptr || width <= 0 || height <= 0)
        return std::nullopt;
    const std::optional<SDL_FPoint> touched = read_full_screen_pointer(window);
    if (!touched)
        return std::nullopt;
    SDL_Event motion{};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.windowID = SDL_GetWindowID(window);
    motion.motion.x = touched->x;
    motion.motion.y = touched->y;
    if (!convert_event_to_frame(renderer, motion))
        return std::nullopt;
    // The window's last row or column is the layout's, over a scaled
    // frame's black bars too.
    return SDL_FPoint{
        std::clamp(motion.motion.x, 0.0F, static_cast<float>(width - 1)),
        std::clamp(motion.motion.y, 0.0F, static_cast<float>(height - 1))
    };
}
#endif

} // namespace

void Runtime::force_rendered_units_budget(std::optional<uint64_t> bytes) noexcept {
    rendered_units_budget_force() = bytes;
}

bool Runtime::radar_contains(float x, float y) const {
    return radar_picture_.width > 0 && radar_picture_.height > 0 &&
           x >= static_cast<float>(radar_picture_.x) && y >= static_cast<float>(radar_picture_.y) &&
           x < static_cast<float>(radar_picture_.x + radar_picture_.width) &&
           y < static_cast<float>(radar_picture_.y + radar_picture_.height);
}

std::optional<oa::sim::ground_orders::Point> Runtime::radar_world_point(float x, float y) {
    if (!radar_contains(x, y) || !selected_tnt_ || radar_map_w_ <= 0 || radar_map_h_ <= 0)
        return std::nullopt;
    using oa::base::geometry::unproject_view_axis;
    const auto column = unproject_view_axis(
        static_cast<int32_t>(x), radar_picture_.width, radar_map_w_, radar_picture_.x
    );
    const auto row = unproject_view_axis(
        static_cast<int32_t>(y), radar_picture_.height, radar_map_h_, radar_picture_.y
    );
    return map_world_point(column, row);
}

std::optional<oa::sim::ground_orders::Point>
Runtime::map_world_point(int32_t map_x, int32_t map_z) {
    if (!selected_tnt_)
        return std::nullopt;
    const oa::sim::unit_movement::Terrain terrain(*selected_tnt_);
    const auto target = oa::sim::gameplay_input::terrain_intersection(
        terrain,
        map_x,
        map_z,
        static_cast<int32_t>(selected_tnt_->attribute_width * 16U),
        static_cast<int32_t>(selected_tnt_->attribute_height * 16U)
    );
    return oa::sim::ground_orders::Point{target.x, target.y, target.z};
}

uint16_t Runtime::pick_radar_unit(float x, float y) {
    if (!match_ || !radar_contains(x, y) || radar_state_.built_for != &match_->state())
        return 0;
    auto& world = match_->state();
    const auto pointer = game_screen_point(x, y);
    world.game.pointer_state[0] = static_cast<uint32_t>(pointer.x);
    world.game.pointer_state[1] = static_cast<uint32_t>(pointer.y);
    return oa::sim::selection::unit_under_pointer(world, on_screen_lists(), selection_hooks());
}

void Runtime::bind_match_view() {
    namespace wr = oa::present::world_renderer;
    namespace layout = oa::ui::display_layout;
    auto& game = match_->state().game;
    game.camera_x = static_cast<uint32_t>(match_camera_x_);
    game.camera_y = static_cast<uint32_t>(match_camera_z_);
    game.view_cells_width = visible_map_width() / OA_MAP_CELL_PIXELS;
    game.view_cells_height = visible_map_height() / OA_MAP_CELL_PIXELS;
    // The off-screen surface is the screen: the visible battlefield with the
    // side column and bars around it (640x480 unzoomed).
    game.offscreen_width = static_cast<uint32_t>(layout::kSourceLeft + visible_map_width());
    game.offscreen_height =
        static_cast<uint32_t>(layout::kSourceTop + visible_map_height() + layout::kSourceBottom);
    // The game view on the game's screen (game_screen_point): the visible map
    // from (128, 32), which is the 640x480 screen's view unzoomed.
    game.battlefield_rect = oa::Rect32{
        layout::kSourceLeft,
        layout::kSourceTop,
        layout::kSourceLeft + visible_map_width() - 1,
        layout::kSourceTop + visible_map_height() - 1
    };
    oa::Rect32 view{};
    if (wr::radar_view_rect(game, view) &&
        std::memcmp(&view, &game.radar_view_rect, sizeof view) != 0) {
        game.radar_view_rect = view;
        game.radar_blink_flags =
            static_cast<uint16_t>(game.radar_blink_flags | wr::radar_flag_redraw);
    }
    // The picks and the list of units on screen take the view as it is drawn.
    const auto shake = view_shake();
    game.camera_x += static_cast<uint32_t>(shake[0]);
    game.camera_y += static_cast<uint32_t>(shake[1]);
}

bool Runtime::issue_radar_orders(float x, float y) {
    namespace input = oa::sim::gameplay_input;
    if (!match_ || !radar_contains(x, y))
        return false;
    // The frame's pointer pass at the press: the unit whose dot is under the
    // pointer, the map point under it and the cursor shown there.
    update_pointer(x, y);
    const auto cursor = static_cast<input::OrderCursor>(pick_match_cursor());
    auto& world = match_->state();
    const auto command = input::pointer_command(world.game);
    if (command == input::OrderCommand::build)
        return place_pending_build_on_radar(x, y);
    switch (input::click_action(world, command, cursor)) {
    case input::ClickAction::none:
        return false;
    case input::ClickAction::select_unit:
        select_match_unit(x, y, 1);
        return true;
    case input::ClickAction::clear_selection:
        clear_local_selection();
        apply_match_hud_for_selection();
        return true;
    case input::ClickAction::issue_command:
        break;
    }
    const auto issued =
        issue_selection_orders(command, hovered_match_unit_, radar_world_point(x, y), queueing());
    if (!issued.empty())
        status_ = std::string(issued);
    // The command ends with the press whether or not a unit took an order.
    finish_issued_command();
    return true;
}

bool Runtime::issue_radar_default_order(float x, float y) {
    namespace input = oa::sim::gameplay_input;
    if (!match_ || !radar_contains(x, y) || selected_match_unit_ == 0)
        return false;
    update_pointer(x, y);
    // The pick is wanted for what it writes into the Game block; the cursor
    // it returns is not needed.
    std::ignore = pick_match_cursor();
    const auto issued = issue_selection_orders(
        input::OrderCommand::default_order, hovered_match_unit_, radar_world_point(x, y), queueing()
    );
    if (issued.empty())
        return false;
    status_ = std::string(issued);
    return true;
}

bool Runtime::issue_map_orders(
    const std::optional<oa::sim::ground_orders::Point>& world, uint16_t target
) {
    if (!match_ || selected_match_unit_ == 0 || match_command_ != MatchCommand::patrol || !world)
        return false;
    if (issue_selection_patrol(*world, target, queueing()))
        finish_issued_command();
    return true;
}

bool Runtime::pan_camera_from_radar(float x, float y) {
    if (!radar_contains(x, y) || radar_map_w_ <= 0 || radar_map_h_ <= 0)
        return false;
    center_camera_on_radar_point(x, y);
    status_ = "Radar";
    return true;
}

std::array<int32_t, 2> Runtime::shown_map_size() const noexcept {
    namespace features = oa::sim::feature_runtime;
    if (match_) {
        const auto& game = match_->state().game;
        if (game.map_pixel_width > 0 && game.map_pixel_height > 0)
            return {game.map_pixel_width, game.map_pixel_height};
    }
    if (!selected_tnt_)
        return {0, 0};
    const auto width = static_cast<int32_t>(selected_tnt_->tile_width * 32U);
    const auto height = static_cast<int32_t>(selected_tnt_->tile_height * 32U);
    return {
        std::max(0, width - features::hidden_right_edge),
        std::max(0, height - features::hidden_bottom_edge)
    };
}

std::array<uint32_t, 2> Runtime::shown_tile_grid() const noexcept {
    if (!selected_tnt_)
        return {0, 0};
    const auto shown = shown_map_size();
    const auto tiles = [](int32_t pixels, uint32_t most) {
        const auto whole = static_cast<uint32_t>((std::max(pixels, 0) + 31) / 32);
        return std::clamp<uint32_t>(whole, std::min<uint32_t>(1, most), most);
    };
    return {
        tiles(shown[0], selected_tnt_->tile_width), tiles(shown[1], selected_tnt_->tile_height)
    };
}

std::array<int32_t, 2> Runtime::view_camera() const {
    return camera_->view_camera();
}

std::array<int32_t, 2> Runtime::resting_camera() const {
    return camera_->limited_camera();
}

void Runtime::step_view_shake(uint32_t tick_before) {
    namespace wr = oa::present::world_renderer;
    if (!match_)
        return;
    auto& game = match_->state().game;
    // A load, a new match or a replay's jump leaves no shake behind.
    if (view_shake_.tick != tick_before)
        view_shake_.offset = {};
    view_shake_.tick = match_timing_.tick;
    if ((game.console_flags & OA_CONSOLE_FLAG_NO_SHAKE) != 0) {
        game.camera_flags = static_cast<uint8_t>(game.camera_flags & ~wr::camera_flag_shake);
        view_shake_.offset = {};
        return;
    }
    const bool shaking = (game.camera_flags & wr::camera_flag_shake) != 0;
    if (!shaking && view_shake_.offset == std::array<int32_t, 2>{})
        return;
    // The game shakes the Game block's camera. It is lent the offset alone, so
    // that the view's own place never moves.
    const uint32_t camera_x = game.camera_x;
    const uint32_t camera_y = game.camera_y;
    const auto settled = [](int32_t offset) {
        return static_cast<uint32_t>(
            oa::base::geometry::glide_axis(offset, 0, wr::camera_glide_max_step)
        );
    };
    game.camera_x = settled(view_shake_.offset[0]);
    game.camera_y = settled(view_shake_.offset[1]);
    wr::camera_shake(game, {&view_shake_.random, [](void* state) {
                                return oa::base::rand15::draw15(*static_cast<uint32_t*>(state));
                            }});
    view_shake_.offset = {static_cast<int32_t>(game.camera_x), static_cast<int32_t>(game.camera_y)};
    game.camera_x = camera_x;
    game.camera_y = camera_y;
    // Half of one pixel is none, so the last pixel would stay for good.
    if (!shaking)
        for (int32_t& offset : view_shake_.offset)
            if (std::abs(offset) == 1)
                offset = 0;
}

std::array<int32_t, 2> Runtime::view_shake() const {
    if (!match_ || !selected_tnt_ || view_shake_.offset == std::array<int32_t, 2>{} ||
        view_shake_.tick != match_timing_.tick || photo_mode() || director_mode() ||
        (match_->state().game.console_flags & OA_CONSOLE_FLAG_NO_SHAKE) != 0)
        return {};
    const auto rest = resting_camera();
    const auto map = shown_map_size();
    const auto along = [](int32_t offset, int32_t at, int32_t last) {
        return std::clamp(at + offset, std::min(at, 0), std::max(at, last)) - at;
    };
    return {
        along(view_shake_.offset[0], rest[0], map[0] - visible_map_width()),
        along(view_shake_.offset[1], rest[1], map[1] - visible_map_height())
    };
}

std::array<double, 2> Runtime::drawn_view_place() const {
    const auto place = match_view_place();
    const auto shake = view_shake();
    return {place[0] + shake[0], place[1] + shake[1]};
}

std::array<int32_t, 2> Runtime::on_map_camera() const {
    if (!selected_tnt_)
        return {match_camera_x_, match_camera_z_};
    const auto [map_width, map_height] = shown_map_size();
    return {
        std::clamp(match_camera_x_, 0, std::max(0, map_width - visible_map_width())),
        std::clamp(match_camera_z_, 0, std::max(0, map_height - visible_map_height()))
    };
}

std::array<double, 2> Runtime::match_view_place() const {
    return camera_->view_place();
}

void Runtime::tell_camera() {
    camera_->use_renderer(TaCamera::renderer(*this));
    camera_->configure(shown_engine_settings());
}

void Runtime::place_match_view(double x, double z) {
    camera_->place_as_given(x, z);
}

oa::present::world_renderer::ViewOffset Runtime::view_offset() const {
    if (screen_ != Screen::match)
        return {};
    const auto offset = camera_->view_offset();
    return {offset[0], offset[1]};
}

std::array<double, 2> Runtime::view_shift() const {
    if (screen_ != Screen::match)
        return {};
    return camera_->view_shift();
}

std::optional<oa::present::world_renderer::MapPixel> Runtime::map_pixel_drawn_at(
    const oa::present::world_renderer::BattlefieldViewport& viewport,
    oa::present::world_renderer::ScreenPoint screen
) const {
    const auto offset = view_offset();
    const auto shift = view_shift();
    if (shift[0] == 0.0 && shift[1] == 0.0)
        return oa::present::world_renderer::screen_to_map_pixel(viewport, screen, offset);
    // The picture moved by the shift shows at a screen point the map
    // pixel it showed the shift before, which lies the shift over the
    // scale before the offset: its whole map pixels go to the viewport's
    // camera and the rest stays the offset.
    const auto scale = static_cast<double>(viewport.scale > 0.0F ? viewport.scale : 1.0F);
    const double across = offset.x - shift[0] / scale;
    const double down = offset.y - shift[1] / scale;
    const double whole_across = std::floor(across);
    const double whole_down = std::floor(down);
    auto moved = viewport;
    moved.source_x += static_cast<int32_t>(whole_across);
    moved.source_y += static_cast<int32_t>(whole_down);
    return oa::present::world_renderer::screen_to_map_pixel(
        moved, screen, {across - whole_across, down - whole_down}
    );
}

std::optional<std::array<double, 2>> Runtime::view_within_limits(double x, double z) const {
    return camera_->within_limits(x, z);
}

void Runtime::remember_placed_view(double x, double z) {
    camera_->remember_view(x, z);
}

void Runtime::set_camera_position(int32_t x, int32_t z, uint32_t flags) {
    camera_->set_position(x, z, flags);
}

void Runtime::centre_view_on(int32_t x, int32_t z) {
    camera_->centre_on(x, z);
}

std::array<uint32_t, 2> Runtime::scene_phase(const WorldScaling& scaling) const {
    if (scaling.method != SceneMethod::none || !(scaling.draw_scale > 0.0F) ||
        !(scaling.draw_scale < 1.0F))
        return {};
    const uint32_t step = oa::present::scene_step(scaling.draw_scale);
    const auto offset = view_offset();
    const auto phase = [step](double into) {
        return static_cast<uint32_t>(std::clamp<double>(
            std::round(into * static_cast<double>(step)), 0.0, static_cast<double>(step - 1)
        ));
    };
    return {phase(offset.x), phase(offset.y)};
}

oa::present::world_renderer::ViewOffset
Runtime::settle_view_offset(bool between, bool on_grid, bool moved_by_card) {
    // A reader's draw of the standard tier's picture leaves the view alone.
    if (accelerated_.suspended)
        return {};
    std::ignore = camera_->settle(between, on_grid, moved_by_card);
    return view_offset();
}

void Runtime::EngineSettingsState::ease_zoom_about_centre(Runtime& runtime, float target) {
    if (!runtime.match_)
        return;
    runtime.tell_camera();
    runtime.camera_->ease_zoom_to(target);
}

float Runtime::least_match_zoom() const noexcept {
    // The furthest zoom out the detail in use allows moves with the renderer.
    camera_->use_renderer(TaCamera::renderer(*this));
    return camera_->zoom_limits()[0];
}

float Runtime::detail_zoom_floor() const noexcept {
    return full_presentation() ? kMinFullBattlefieldZoom : kMinBattlefieldZoom;
}

bool Runtime::far_view_frame() const noexcept {
    return screen_ == Screen::match && !director_mode() &&
           far_view_zoom(match_zoom_, detail_zoom_floor());
}

bool Runtime::zoomed_out_units_frame() const noexcept {
    namespace settings = oa::ui::engine_settings;
    // A photo keeps models at every zoom; memory and reach still bound dots_frame.
    if (screen_ != Screen::match || director_mode() || photo_mode() || !(match_zoom_ > 0.0F))
        return false;
    const settings::EngineSettings chosen =
        engine_settings_ ? engine_settings_->current : settings::EngineSettings{};
    if (chosen.zoomed_out_units != settings::ZoomedOutUnits::dots)
        return false;
    if (chosen.zoomed_out_after != settings::ZoomedOutAfter::unit_size || !match_)
        return match_zoom_ < settings::zoomed_out_zoom(chosen.zoomed_out_after);
    const auto angles = live_renderer_active() ? live_camera_angles() : std::array<float, 2>{};
    const renderer_live_camera::State camera{angles[0], angles[1], live_renderer_unlocked()};
    renderer_live_camera::Matrix projection{};
    if (!renderer_live_camera::projection(camera, {}, projection))
        return match_zoom_ < unit_detail_transition::unknown_size_zoom;
    const unit_detail_transition::Projection axes{
        projection[0], projection[1], projection[2], projection[4], projection[5], projection[6]
    };
    unit_detail_transition::State first;
    auto& state = match_models_ && match_models_->match == match_.get()
                      ? match_models_->unit_transition
                      : first;
    try {
        // Immutable mesh dimensions are derived once per loaded model;
        // no unit's transformed geometry or collision footprint is sampled.
        return unit_detail_transition::as_dots_with_geometry(
            state, match_->world().record, match_->simulation().tick, axes, match_zoom_, [this] {
                static thread_local unit_detail_transition::GeometryCache geometry;
                return geometry.prepare(loaded_commander_types_);
            }
        );
    } catch (const std::bad_alloc&) {
        state.average = {};
        state.sampled = state.decided = false;
        return match_zoom_ < unit_detail_transition::unknown_size_zoom;
    }
}

bool Runtime::dots_frame() const noexcept {
    if (screen_ != Screen::match || director_mode() || !(match_zoom_ > 0.0F))
        return false;
    if (zoomed_out_units_frame())
        return true;
    // At every zoom, models whose drawing would take more of the machine's
    // memory than it can spare are drawn as dots. Past the drawing's floor,
    // so is a view whose units drawn reach farther from the camera than the
    // models' places do.
    const auto zoom = static_cast<double>(match_zoom_);
    const double wide = static_cast<double>(match_layout_.battlefield_width()) / zoom;
    const double high = static_cast<double>(match_layout_.battlefield_height()) / zoom;
    if (wide * high * static_cast<double>(kModelBridgeBytesPerMapPixel) >
        static_cast<double>(rendered_units_budget()))
        return true;
    if (!far_view_frame())
        return false;
    return std::max(wide, high) + kFarCullMarginMapPixels > kMostModelOffset;
}

uint64_t Runtime::rendered_units_budget() const noexcept {
    // The machine's physical memory and, on Windows, its free address space,
    // read once.
    static const uint64_t physical = [] {
        oa::platform::SystemMemorySample sample{};
        return oa::platform::sample_system_memory(&sample) ? sample.physical : uint64_t{0};
    }();
    static const std::optional<uint64_t> address = oa::platform::available_virtual_bytes();
    constexpr bool narrow = sizeof(void*) <= 4;
    uint64_t budget = oa::present::model::bridge_byte_budget(physical, address, narrow);
    if (const std::optional<uint64_t> forced = rendered_units_budget_override()) {
        budget = *forced;
        if (narrow) {
            uint64_t cap = address ? *address : kRenderedUnitsAddressCap;
            constexpr uint64_t addressable = uint64_t{2} << 30;
            if (cap > addressable)
                cap = addressable;
            if (budget > cap)
                budget = cap;
        }
    }
    return budget;
}

float Runtime::most_match_zoom() const noexcept {
    return camera_->zoom_limits()[1];
}

void Runtime::step_match_zoom() {
    // Each frame of a match: a match that turns out to be shared or a replay
    // goes back to the base path credit (Engine Limits' pathfinding setting).
    EngineSettingsState::hold_path_credit(*this, current_extension_state());
    tell_camera();
    CameraFrame frame;
    frame.time_ns = frame_time_ns_;
    camera_->ease_zoom(frame);
}

void Runtime::handle_match_zoom(
    float wheel_y, float pointer_x, float pointer_y, bool follow_pointer
) {
    tell_camera();
    camera_->zoom_by_steps(wheel_y, pointer_x, pointer_y, follow_pointer);
}

bool Runtime::zoom_match_from_key(std::string_view id) {
    if (screen_ != Screen::match || match_ == nullptr ||
        (id != "camera.zoom-in-key" && id != "camera.zoom-out-key" && id != "camera.zoom-reset"))
        return false;
    tell_camera();
    return camera_->take_action(id, nullptr);
}

void Runtime::pan_match_camera() {
    // Neither keys nor the pointer move the director's camera.
    if (screen_ != Screen::match || !selected_tnt_ || director_mode())
        return;
    // A middle-click pan ends when the match does.
    if (middle_pan_.phase != middle_pan::Phase::idle &&
        (match_ == nullptr || match_paused_ || match_finished_))
        camera_->end_middle_pan();
    // A --frame-rate run's held scroll is an arrow key.
    const int scroll = frame_run_clock_ns_ ? frame_run_scroll_ : 0;
    // Only the pan actions scroll, as in 3.1c: the letter keys stay the
    // game's own commands (A attack, S stop and so on). A modifier never
    // stops an arrow that is held. While the order buttons hold the keyboard
    // and their ring is showing, an arrow moves that ring and does not pan.
    // A pan that was moved onto another key still scrolls.
    const bool arrows_move_the_ring =
        hud_buttons_focused_ && oa_layer_ != nullptr && oa_layer_->family_ring_shown();
    // While Area is the picture, the arrows grow the mark. The same keys
    // are still held as pan, so this frame skips that pan.
    const bool arrows_grow_the_mark = photo_mode() && photo_poster_takes_drag();
    // An open chat line keeps the keys for its text. The screen's edges still
    // scroll, as in 3.1c.
    const bool keys_taken = arrows_grow_the_mark || input_contexts().text_entry;
    const bool left = !keys_taken && action_key_held("camera.pan-left", arrows_move_the_ring);
    const bool right = !keys_taken && action_key_held("camera.pan-right", arrows_move_the_ring);
    const bool up = !keys_taken && action_key_held("camera.pan-up", arrows_move_the_ring);
    const bool down = !keys_taken && action_key_held("camera.pan-down", arrows_move_the_ring);
    CameraFrame frame;
    frame.time_ns = frame_time_ns_;
    frame.pan_x = CameraFrame::scroll_direction(left || scroll < 0, right || scroll > 0);
    frame.pan_z = CameraFrame::scroll_direction(up, down);
    frame.pointer_x = match_pointer_x_;
    frame.pointer_y = match_pointer_y_;
    frame.frame_width = match_layout_.width;
    frame.frame_height = match_layout_.height;
    // Off stops this edge scroll only. Arrow keys above, and the touch HUD's
    // edge band while a drag is held, keep moving the view.
    if (engine_settings_state().current.edge_scroll) {
        // The pointer on the screen's outermost pixels scrolls toward that edge,
        // and in a corner both ways, whatever panel lies under it, as in 3.1c: in
        // full screen and in a window alike, while the pointer is in the window
        // at a place SDL has reported on this screen. On macOS a full-screen
        // window may lie below the camera housing of a MacBook's display, and a
        // pointer in the strip beside the housing, outside the window past its
        // top edge, touches that edge (full_screen_pointer).
        const auto flags = sdl_.window != nullptr ? SDL_GetWindowFlags(sdl_.window) : 0u;
        std::optional<SDL_FPoint> touched;
        if (match_pointer_known_ && (flags & SDL_WINDOW_MOUSE_FOCUS) != 0)
            touched = SDL_FPoint{match_pointer_x_, match_pointer_y_};
#ifdef SDL_PLATFORM_MACOS
        else if ((flags & SDL_WINDOW_MOUSE_FOCUS) == 0)
            touched = full_screen_edge_point(
                sdl_.window, sdl_.renderer, match_layout_.width, match_layout_.height
            );
#endif
        if (touched) {
            // A window point covers several pixels on a high-density display, and
            // the pointer rests on the outermost point, not the outermost pixel;
            // on a window at native density the layout is in window points. A
            // scaled frame's pixels to a window point are its width over the
            // points it is presented across.
            float per_point = SDL_GetWindowPixelDensity(sdl_.window);
            SDL_FRect presented{};
            const bool scaled = scaled_frame_width_ > 0 &&
                                SDL_GetRenderLogicalPresentationRect(sdl_.renderer, &presented) &&
                                presented.w > 0.0F;
            if (scaled)
                per_point = per_point * static_cast<float>(match_layout_.width) / presented.w;
            frame.edge_point = {touched->x, touched->y};
            frame.edge_depth = edge_scroll_depth(at_native_density(flags) && !scaled, per_point);
        }
    }
    tell_camera();
    if (camera_->scroll(frame))
        replay_release_unit_follow();
}

void Runtime::scroll_match_view_by(double screen_dx, double screen_dy) {
    // A turned view whose frame failed stays until it is drawn again.
    if (live_renderer_active() && live_renderer_failed())
        return;
    tell_camera();
    camera_->scroll_by(screen_dx, screen_dy);
}

void Runtime::scroll_match_view(int32_t way_x, int32_t way_z, double step) {
    if (step > 0.0)
        scroll_match_view_by(std::clamp(way_x, -1, 1) * step, std::clamp(way_z, -1, 1) * step);
}

void Runtime::issue_resume_or_repair(uint16_t id) {
    issue_resume_or_repair_from(selected_match_unit_, id, queueing());
}

void Runtime::issue_resume_or_repair_from(uint16_t source, uint16_t id, bool queue) {
    if (source == 0 || id == 0 || source == id)
        return;
    auto& slot = match_->world().slots[id];
    const auto unfinished = slot.unit && slot.build_remaining != 0.0F;
    if (unfinished) {
        match_->issue_help_build(source, id, queue);
        status_ = "Resume construction";
    } else {
        match_->issue_repair(source, id, queue);
        status_ = "Repair";
    }
}

void Runtime::issue_match_move(float x, float y, bool queue) {
    if (!match_ || !selected_tnt_ || selected_match_unit_ == 0)
        return;
    if (radar_contains(x, y)) {
        // A press on the radar is the radar's whether or not it gave orders.
        std::ignore = issue_radar_orders(x, y);
        return;
    }
    // The ground drawn under the point, a whole map pixel as orders take.
    const auto target = ground_point_under(x, y);
    if (!target)
        return;
    issue_selection_move(*target, hovered_match_unit_, queue);
}

void Runtime::issue_selection_move(
    const oa::sim::ground_orders::Point& point, uint16_t pointer_unit, bool queue
) {
    if (!match_ || selected_match_unit_ == 0)
        return;
    try {
        // Each unit moves to its own point, keeping its place in the
        // selection around the ground under the pointer. The unit under the
        // pointer is not counted in the centre and takes no order.
        const auto command = oa::sim::gameplay_input::OrderCommand::move;
        const auto bound = group_order_bound_unit(command, pointer_unit);
        const auto centre = local_selection_centre(bound);
        for_each_selected([&](uint16_t id) {
            if (id == bound)
                return;
            const auto at = group_order_destination(centre, command, id, 0, point);
            if (!cancels_queued_command(id, command, 0, at, queue) && match_->takes_move_order(id))
                match_->issue_ground_move(id, at, queue);
        });
    } catch (const std::exception& error) {
        status_ = std::string("move command: ") + error.what();
        std::cerr << "unsupported operation: " << status_ << '\n';
    }
}

void Runtime::issue_match_patrol(float x, float y, bool queue) {
    if (!match_ || !selected_tnt_ || selected_match_unit_ == 0)
        return;
    // The ground drawn under the point, a whole map pixel as orders take.
    const auto target = ground_point_under(x, y);
    if (!target)
        return;
    std::ignore = issue_selection_patrol(*target, hovered_match_unit_, queue);
}

bool Runtime::issue_selection_patrol(
    const oa::sim::ground_orders::Point& point, uint16_t pointer_unit, bool queue
) {
    namespace input = oa::sim::gameplay_input;
    if (!match_ || selected_match_unit_ == 0)
        return false;
    try {
        // Each unit patrols to its own point, keeping its place in the
        // selection around the point. The unit under the pointer is not
        // counted in the centre and takes no order. A unit the order table
        // gives no patrol, one that cannot patrol, is counted in the centre
        // but takes no order either.
        const auto command = input::OrderCommand::patrol;
        const auto bound = group_order_bound_unit(command, pointer_unit);
        const auto centre = local_selection_centre(bound);
        const auto& world = match_->state();
        const auto* aimed = bound != 0 ? oa::world_unit_at(&world, bound) : nullptr;
        const oa::FixedVec3 position{point[0], point[1], point[2]};
        const auto hooks = order_cursor_hooks();
        for_each_selected([&](uint16_t id) {
            const auto* actor = oa::world_unit_at(&world, id);
            if (id == bound || actor == nullptr ||
                input::unit_order(world, command, *actor, aimed, &position, hooks) ==
                    input::UnitOrder::none)
                return;
            const auto at = group_order_destination(centre, command, id, 0, point);
            if (!cancels_queued_command(id, command, 0, at, queue))
                match_->issue_patrol(id, at, queue);
        });
    } catch (const std::exception& error) {
        status_ = std::string("patrol command: ") + error.what();
        std::cerr << "unsupported operation: " << status_ << '\n';
        return false;
    }
    status_ = "Patrol";
    return true;
}

} // namespace oa::app
