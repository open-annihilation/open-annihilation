// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's view under the mouse: the middle-button pan, the wheel's zoom
// and the camera chords of the player's key layout.

#include "match_setup.hpp"

#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/camera_inversion.hpp"
#include "oa/app/shell/camera_view.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/key_bindings/layout_file.hpp"
#include "oa/ui/settings/profile.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <tuple>

namespace oa::kingdoms::app {

namespace {

namespace keys = oa::ui::key_bindings;
namespace library = oa::data::key_library;
namespace choices = oa::ui::engine_settings;

/// The player's key layout, by its package id.
constexpr std::string_view layout_preference = "open-annihilation.keys.layout";
constexpr std::string_view built_in_layout = "oa-default";

/// The panels beside and below the playfield, as the desktop's bounds leave them.
constexpr int32_t panel_columns = 128;
constexpr int32_t panel_rows = 48;

/// The camera actions whose chords the battle reads.
constexpr std::array<std::string_view, 8> camera_actions{
    "pointer.camera-orbit",
    "camera.zoom-in",
    "camera.zoom-out",
    "camera.classic-view",
    "camera.unlocked",
    "camera.zoom-in-key",
    "camera.zoom-out-key",
    "camera.zoom-reset",
};

/// Turns an installed manifest into a layout; false when it holds an error.
[[nodiscard]] bool read_layout(const library::Installed& installed, keys::Layout& layout) {
    std::vector<keys::LayoutProblem> problems;
    return keys::layout_from_manifest(installed.manifest, nullptr, layout, problems) &&
           std::all_of(problems.begin(), problems.end(), [](const keys::LayoutProblem& problem) {
               return problem.warning;
           });
}

[[nodiscard]] match_calls::Setup& setup_of(void* context) {
    return *static_cast<match_calls::Setup*>(context);
}

/// Draws the world at one size into a rectangle of the screen's picture at another.
void scale_world(
    const present::surface::Frame& world,
    int32_t columns,
    int32_t rows,
    present::surface::Frame& screen,
    const present::core::PictureRect& area
) {
    const int32_t width = present::live::edge_span(area.x1, area.x2);
    const int32_t height = present::live::edge_span(area.y1, area.y2);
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
    const std::filesystem::path& user_folder
) {
    CameraChoices made;
#ifdef __APPLE__
    made.platform.primary_is_meta = true;
#endif
    oa::platform::preferences::Values values;
    if (preferences)
        values = oa::platform::preferences::load(*preferences);
    made.settings = oa::ui::settings::read_kingdoms_settings(values, {}).current;

    const auto listing =
        library::list_installed(user_folder / std::string(library::keys_folder_name));
    std::string id(built_in_layout);
    if (const auto asked = values.find(std::string(layout_preference));
        asked != values.end() && !asked->second.empty() && asked->second != "same")
        id = asked->second;
    keys::ResolveInput input;
    keys::Layout chosen;
    keys::Layout own;
    if (id != built_in_layout) {
        const auto* installed = library::find(listing, id);
        if (installed != nullptr && read_layout(*installed, chosen)) {
            input.base = chosen.base;
            input.chosen = &chosen;
        } else {
            made.problem = "Key layout " + id +
                           (installed == nullptr ? " is not installed" : " cannot be read") +
                           "; the built-in layout is used.";
            id = built_in_layout;
        }
    }
    // The player's own changes sit in a folder named for the layout they change.
    const auto own_folder = library::own_folder_name(id);
    for (const auto& installed : listing.layouts)
        if (installed.folder.filename() == own_folder && read_layout(installed, own))
            input.own = &own;
    const auto keyboard = keys::KeyboardMap::us();
    input.keyboard = &keyboard;
    input.platform = made.platform;
    made.layout = keys::resolve(input);
    return made;
}

namespace match_calls {

namespace {

/// The facts the shared camera asks of a Kingdoms match.
[[nodiscard]] oa::app::CameraAdapter camera_adapter(Setup& state) {
    oa::app::CameraAdapter adapter;
    adapter.context = &state;
    adapter.play_area = [](void* context) {
        const auto& area = battle_screen_area(setup_of(context));
        return oa::app::CameraArea{
            area.x1,
            area.y1,
            present::live::edge_span(area.x1, area.x2),
            present::live::edge_span(area.y1, area.y2)
        };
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
        const auto speed =
            std::bit_cast<ui::frontend::messages::InterfaceSettings>(setup_of(context).speed);
        return oa::app::frame_pacing::scroll_distance(
            static_cast<uint8_t>(std::clamp<int32_t>(speed.scroll_speed, 0, UINT8_MAX)), elapsed_ns
        );
    };
    adapter.start_view = [](void* context) -> std::optional<std::array<int32_t, 2>> {
        const auto& game = setup_of(context).game;
        return std::array<int32_t, 2>{game.view_x, game.view_y};
    };
    adapter.follow_stopped = [](void* context) {
        present::view::render_clear_view_focus(setup_of(context).game);
    };
    return adapter;
}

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
             share(
                 present::live::edge_span(area.x1, area.x2), static_cast<int32_t>(game.screen_div_x)
             ),
             share(
                 present::live::edge_span(area.y1, area.y2), static_cast<int32_t>(game.screen_div_y)
             )}
        )
    );
}

/// The event and the battle's state as the camera chords read them.
[[nodiscard]] present::live::BattleIo battle_io(Setup& state, const MenuEvent& event) {
    auto& keyboard = *state.walk_state.keyboard;
    const bool control = keyboard.held(present::live::control_key);
    const auto& area = battle_screen_area(state);
    present::live::BattleIo io{
        .report = state.report,
        .kind = static_cast<int>(event.kind),
        .key = event.key,
        .scancode = event.scancode,
        .alt = present::live::either(event.system, keyboard.alt_down()),
        .shift = keyboard.held(present::live::shift_key),
        .control = control,
        .meta = event.primary && !control,
        .right = event.right,
        .middle = event.middle,
        .focused = event.focused,
        .notches = event.notches,
        .x = event.x,
        .y = event.y,
        .play_x1 = area.x1,
        .play_y1 = area.y1,
        .play_x2 = area.x2,
        .play_y2 = area.y2,
        .view_x = state.game.view_x,
        .view_y = state.game.view_y,
    };
    if (state.camera) {
        io.chords = &state.camera->chords();
        io.platform = state.camera->platform();
    }
    return io;
}

} // namespace

MatchCamera::MatchCamera(Setup& state)
    : state_(state), screen_(state.play_area), camera_(camera_adapter(state)) {
}

void MatchCamera::choose(const CameraChoices& chosen) {
    settings_ = chosen.settings;
    // The match has no ground to draw past the map's edge.
    settings_.view_past_map_edge = choices::ViewPastMapEdge::off;
    camera_.configure(settings_);
    camera_.use_layout(chosen.layout, chosen.platform);
    camera_.use_renderer(
        {.turned_drawable = false, .furthest_zoom = furthest_zoom(state_, screen_)}
    );
    platform_ = chosen.platform;
    chords_.clear();
    for (const auto action : camera_actions)
        for (const auto& bound : chosen.layout.actions)
            if (bound.id == action)
                for (const auto& chord : bound.chords)
                    chords_.push_back({.action = action, .chord = chord.chord, .parsed = true});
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

bool MatchCamera::live_view() const {
    return state_.picture != nullptr && present::live::camera_turned(state_.picture->live_camera);
}

float MatchCamera::wheel(float notches) const noexcept {
    return oa::app::camera_inversion::wheel_zoom(notches, {.zoom = settings_.invert_mouse_zoom});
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

void MatchCamera::follow_battle() {
    const auto& game = state_.game;
    if (game.view_x == placed_x_ && game.view_y == placed_z_)
        return;
    placed_x_ = game.view_x;
    placed_z_ = game.view_y;
    camera_.set_position(placed_x_, placed_z_, 0);
}

void MatchCamera::place(int32_t x, int32_t z) {
    auto& game = state_.game;
    present::view::render_set_view_or_target(
        game, x, z, present::live::no_glide, state_.view_radar
    );
    placed_x_ = game.view_x;
    placed_z_ = game.view_y;
}

void MatchCamera::fit() {
    const float zoom = camera_.zoom();
    if (zoom == shown_zoom_)
        return;
    shown_zoom_ = zoom;
    const int32_t columns =
        oa::app::visible_map_pixels(present::live::edge_span(screen_.x1, screen_.x2), zoom);
    const int32_t rows =
        oa::app::visible_map_pixels(present::live::edge_span(screen_.y1, screen_.y2), zoom);
    auto& game = state_.game;
    ui::hud::set_hud_bounds(
        game,
        state_.play_area,
        static_cast<uint32_t>(columns + panel_columns),
        static_cast<uint32_t>(rows + panel_rows)
    );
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
    // The live picture draws the classic view at its own scale only.
    state_.picture = zoomed() ? nullptr : state_.live_ground;
}

std::pair<float, float> MatchCamera::pan_pointer() const {
    if (!live_view())
        return {pointer_x_, pointer_y_};
    const auto& pan = camera_.state().middle_pan;
    const float across = pointer_x_ - pan.anchor_x;
    const float down = pointer_y_ - pan.anchor_y;
    oa::app::renderer_live_camera::Matrix matrix{};
    float ground_x = 0.0F;
    float ground_z = 0.0F;
    if (!present::live::battle_view_matrix(
            state_.picture->live_camera,
            state_.game.view_x,
            state_.game.view_y,
            present::live::edge_span(screen_.x1, screen_.x2),
            present::live::edge_span(screen_.y1, screen_.y2),
            [&](int32_t x, int32_t z) { return battle_height(state_, MapPixel{x, z}); },
            matrix
        ) ||
        !oa::app::renderer_live_camera::pan_delta(matrix, across, down, ground_x, ground_z))
        return {pointer_x_, pointer_y_};
    // The turn changes which way the pan goes; how far the pointer is keeps its speed.
    const float length = std::hypot(ground_x, ground_z);
    if (!(length > 0.0F))
        return {pointer_x_, pointer_y_};
    const float share = std::hypot(across, down) / length;
    return {pan.anchor_x + ground_x * share, pan.anchor_y + ground_z * share};
}

void MatchCamera::step() {
    follow_battle();
    const auto& game = state_.game;
    const int32_t view_x = game.view_x;
    const int32_t view_y = game.view_y;
    oa::app::CameraFrame frame{.time_ns = frame_time()};
    const auto move = [&] {
        const auto to = camera_.view_camera();
        fit();
        if (to[0] != placed_x_ || to[1] != placed_z_)
            place(to[0], to[1]);
    };
    if (state_.pause_menu)
        camera_.end_middle_pan();
    camera_.ease_zoom(frame);
    move();
    std::tie(frame.pointer_x, frame.pointer_y) = pan_pointer();
    if (!state_.pause_menu)
        std::ignore = camera_.scroll(frame);
    move();
    // A zoom under way is named once, where it arrives.
    if (camera_.zoom() != camera_.state().zoom_target)
        return;
    if (view_x != game.view_x || view_y != game.view_y || told_zoom_ != shown_zoom_)
        *state_.report << "Camera view " << game.view_x << ',' << game.view_y << " zoom "
                       << shown_zoom_ << " at tick " << game.sim_tick << ".\n";
    told_zoom_ = shown_zoom_;
}

bool MatchCamera::take(const MenuEvent& event, const present::live::BattleIo& io) {
    using Kind = MenuEvent::Kind;
    follow_battle();
    const PanReport pan_report{*this, panning()};
    auto input = present::live::chord_event(io);
    oa::app::CameraPointer pointer{
        .x = static_cast<float>(event.x),
        .y = static_cast<float>(event.y),
        .wheel = event.notches,
    };
    if (focused_ && !event.focused) {
        oa::app::CameraPointer lost;
        lost.focus_lost = true;
        std::ignore = camera_.take_middle_pan(nullptr, lost, false);
    }
    focused_ = event.focused;
    const bool field = !state_.diplomacy && !state_.battle_map->expanded &&
                       present::live::inside_span(
                           event.x, event.y, screen_.x1, screen_.y1, screen_.x2, screen_.y2
                       ) &&
                       !on_battle_radar(nullptr, *state_.battle_map, event.x, event.y);
    const auto action = present::live::matched_action(io);
    switch (event.kind) {
    case Kind::move:
        pointer.moved = true;
        pointer.dx = pointer.x - std::exchange(pointer_x_, pointer.x);
        pointer.dy = pointer.y - std::exchange(pointer_y_, pointer.y);
        camera_.move_pointer(pointer.x, pointer.y);
        return camera_.take_middle_pan(nullptr, pointer, field);
    case Kind::press:
    case Kind::release: {
        pointer_x_ = pointer.x;
        pointer_y_ = pointer.y;
        // The orbit's own chord turns the live picture where there is one.
        const auto* live = state_.live_ground;
        const bool orbit = action == "pointer.camera-orbit" && live != nullptr &&
                           (live->presenter.graphics || !live->told_refusal);
        const bool turning = live != nullptr && live->orbiting;
        return !orbit && !turning && camera_.take_middle_pan(&input, pointer, field);
    }
    case Kind::wheel:
        // A turn of the wheel ends a pan and does not zoom.
        if (camera_.take_middle_pan(&input, pointer, field))
            return true;
        if (live_view())
            return !field || !settings_.wheel_zoom;
        if (field)
            std::ignore = camera_.take_wheel(input, pointer);
        return true;
    case Kind::battle_menu:
        // Escape stops a pan before it opens the menu.
        input.down = true;
        [[fallthrough]];
    case Kind::key:
        if (camera_.take_middle_pan(&input, pointer, field))
            return true;
        if ((action == "camera.zoom-in-key" || action == "camera.zoom-out-key" ||
             action == "camera.zoom-reset") &&
            !live_view() &&
            state_.keys
                .find(present::live::claim_code(io.kind, io.key, io.alt, io.shift, io.control))
                .empty())
            return camera_.take_action(action, &input);
        return false;
    default:
        return false;
    }
}

void MatchCamera::hand_to_live() {
    const float zoom = shown_zoom_;
    camera_.zoom_about(
        1.0F / zoom,
        static_cast<float>(screen_.x1 + screen_.x2 + 1) * 0.5F,
        static_cast<float>(screen_.y1 + screen_.y2 + 1) * 0.5F
    );
    // The reciprocal can miss the classic scale by a rounding.
    camera_.state().zoom = camera_.state().zoom_target = 1.0F;
    const auto to = camera_.view_camera();
    fit();
    place(to[0], to[1]);
    if (!state_.picture)
        return;
    state_.picture->live_camera = {};
    state_.picture->live_camera.zoom = zoom;
}

bool MatchCamera::map_pointer() {
    auto& game = state_.game;
    const int32_t x = game.mouse_x;
    const int32_t y = game.mouse_y;
    if (!zoomed() || native_pointer_ || state_.battle_map->expanded)
        return false;
    // A drag begun on the playfield keeps the map's scale past its edge.
    constexpr uint32_t drag_held = 8;
    if (!(game.command_flags & drag_held) &&
        (!present::live::inside_span(x, y, screen_.x1, screen_.y1, screen_.x2, screen_.y2) ||
         on_battle_radar(nullptr, *state_.battle_map, x, y)))
        return false;
    native_pointer_.emplace(x, y);
    const auto& area = state_.play_area;
    game.mouse_x = area.x1 + (x - screen_.x1) * present::live::edge_span(area.x1, area.x2) /
                                 present::live::edge_span(screen_.x1, screen_.x2);
    game.mouse_y = area.y1 + (y - screen_.y1) * present::live::edge_span(area.y1, area.y2) /
                                 present::live::edge_span(screen_.y1, screen_.y2);
    return true;
}

void MatchCamera::release_pointer() {
    if (!native_pointer_)
        return;
    state_.game.mouse_x = native_pointer_->first;
    state_.game.mouse_y = native_pointer_->second;
    native_pointer_.reset();
}

void MatchCamera::begin_world() {
    if (!zoomed())
        return;
    auto& software = *state_.software;
    const auto& area = state_.play_area;
    const int32_t width = present::live::edge_span(area.x1, area.x2) + panel_columns;
    const int32_t height = present::live::edge_span(area.y1, area.y2) + panel_rows;
    if (!world_ || world_->width() != width || world_->height() != height)
        world_.emplace(width, height);
    std::swap(software.frame, *world_);
    software.world_drawn = [](void* owner) { setup_of(owner).camera->finish_world(); };
    std::ignore = map_pointer();
}

void MatchCamera::finish_world() {
    release_pointer();
    auto& software = *state_.software;
    std::swap(software.frame, *world_);
    const auto& area = state_.play_area;
    scale_world(
        *world_,
        present::live::edge_span(area.x1, area.x2),
        present::live::edge_span(area.y1, area.y2),
        software.frame,
        screen_
    );
    auto& view = state_.battle;
    view.display.width = software.frame.width();
    view.display.height = software.frame.height();
    view.overlay.screen_height = software.frame.height();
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
    auto io = battle_io(state, event);
    if (state.camera) {
        if (state.camera->take(event, io))
            return true;
        if (event.kind == MenuEvent::Kind::wheel)
            io.notches = state.camera->wheel(io.notches);
        if (state.camera->zoomed() && state.live_ground && state.live_ground->presenter.graphics &&
            present::live::matched_action(io) == "pointer.camera-orbit") {
            state.camera->hand_to_live();
            io.view_x = state.game.view_x;
            io.view_y = state.game.view_y;
        }
    }
    // Software and Hardware 2D keep a null picture. Their pointer and keys still apply.
    if (auto* picture = state.picture) {
        io.camera = &picture->live_camera;
        io.orbiting = &picture->orbiting;
        io.orbit_x = &picture->orbit_x;
        io.orbit_y = &picture->orbit_y;
        io.told = &picture->told_refusal;
        io.graphics = picture->presenter.graphics;
        io.layered = present::live::layered_choice(
            static_cast<int>(picture->presenter.path()),
            static_cast<int>(oa::app::GroundPath::layered)
        );
        if (present::live::take_battle_camera(
                io,
                [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); },
                [&](int32_t code) { return state.keys.find(code); },
                [&](present::live::Point point) {
                    sample_battle_pointer(state, point.x, point.y, event.focused);
                }
            ))
            return true;
    }
    // Only the left and right buttons select and command.
    return event.kind == MenuEvent::Kind::wheel || event.middle;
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

void set_battle_camera(LiveBattle& battle, const CameraChoices& choices) {
    if (!battle.state || !battle.state->battle_map || !battle.state->software)
        return;
    auto& state = *battle.state;
    if (!state.camera)
        state.camera = std::make_unique<MatchCamera>(state);
    state.camera->choose(choices);
    if (!choices.problem.empty())
        *state.report << choices.problem << '\n';
}

} // namespace oa::kingdoms::app
