// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "session.hpp"

#include "oa/app/content/library.hpp"
#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/screen_size.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/shell/window_surface.hpp"
#include "oa/platform/display_modes/sdl.hpp"
#include "oa/platform/render_probe.hpp"
#include "oa/present/output.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/library.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace oa::fixture_game {
namespace {

namespace drawing = oa::present::drawing;
namespace keys = oa::ui::key_bindings;
namespace kit = oa::ui::kit;
namespace settings = oa::ui::engine_settings;
namespace shell = oa::app;
using shell::ScreenInput;
using shell::ScreenInputKind;

constexpr int32_t word_bytes = 4;
/// The side of the radar, which is as wide as the side column.
constexpr int32_t radar_side = 256;

/// The front end's one control: it starts the match.
constexpr kit::Rect door{440, 560, 400, 120};
// Where the front end leaves room for the layer's buttons.
constexpr kit::Rect library_button{16, 16, 40, 40};
constexpr kit::Rect settings_button{64, 16, 40, 40};
/// The in-match menu, in the side column, and its room for Settings.
constexpr kit::Rect match_menu{0, 320, 256, 240};
constexpr kit::Rect match_button{4, 400, 248, 72};
/// The numbers of the fixture's two screens, for the layer.
constexpr shell::ScreenId front_screen = 1;
constexpr shell::ScreenId match_screen = 2;
/// The number the renderers know the run's one match by.
constexpr uint64_t match_number = 1;

Session& session_of(void* context) {
    return *static_cast<Session*>(context);
}

bool inside(const kit::Rect& area, float x, float y) {
    return kit::contains(
        area, {static_cast<int32_t>(std::floor(x)), static_cast<int32_t>(std::floor(y))}
    );
}

/// An event as the OA layer takes it, or nothing for another kind.
std::optional<ScreenInput> screen_input(const SDL_Event& event, float x, float y) {
    ScreenInput input;
    input.x = x;
    input.y = y;
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        input.kind = event.key.down ? ScreenInputKind::key_down : ScreenInputKind::key_up;
        input.key = event.key.key;
        input.modifiers = event.key.mod;
        return input;
    case SDL_EVENT_TEXT_INPUT:
        input.kind = ScreenInputKind::text;
        input.text = event.text.text;
        return input;
    case SDL_EVENT_MOUSE_MOTION:
        input.kind = ScreenInputKind::pointer_move;
        return input;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        input.kind =
            event.button.down ? ScreenInputKind::pointer_down : ScreenInputKind::pointer_up;
        input.button = event.button.button;
        input.clicks = event.button.clicks;
        return input;
    case SDL_EVENT_MOUSE_WHEEL:
        input.kind = ScreenInputKind::wheel;
        input.wheel_y = event.wheel.y;
        return input;
    default:
        return std::nullopt;
    }
}

/// Copies a battlefield's picture into its part of the frame.
void lay_down(const Picture& target, std::vector<uint32_t>& words) {
    const Picture drawn{words.data(), target.width * word_bytes, target.width, target.height};
    drawing::copy_plane_clipped(target, drawn, 0, 0, [](uint32_t* out, uint32_t word) {
        *out = word;
    });
}

/// Room for a battlefield's picture.
std::vector<uint32_t> room_for(const Picture& target) {
    return std::vector<uint32_t>(
        static_cast<std::size_t>(target.width) * static_cast<std::size_t>(target.height)
    );
}

} // namespace

shell::GameHooks Session::hooks() {
    shell::GameHooks hooks;
    hooks.context = this;
    hooks.create = [](void* context) { return session_of(context).create(); };
    hooks.receive_input = [](void* context) { return session_of(context).receive_input(); };
    hooks.step = [](void* context) { return session_of(context).step(); };
    hooks.produce_frame = [](void* context) { session_of(context).produce_frame(); };
    hooks.shutdown = [](void* context) { session_of(context).shutdown(); };
    return hooks;
}

// -- What the shared code is given --------------------------------------------

shell::CameraAdapter Session::camera_adapter() {
    shell::CameraAdapter adapter;
    adapter.context = this;
    adapter.play_area = [](void* context) {
        const auto area = session_of(context).battlefield();
        return shell::CameraArea{area.x, area.y, area.width, area.height};
    };
    adapter.shown_map = [](void*) {
        return std::array{map_cells_x * cell_pixels, map_cells_y * cell_pixels};
    };
    adapter.height_at = [](void*, int32_t x, int32_t z) {
        return static_cast<float>(height_at(x, z));
    };
    adapter.scroll_distance = [](void*, uint64_t elapsed_ns) {
        constexpr double pixels_a_second = 600.0;
        return pixels_a_second * static_cast<double>(elapsed_ns) / SDL_NS_PER_SECOND;
    };
    adapter.start_view = [](void*) { return std::optional(std::array{64, 32}); };
    return adapter;
}

shell::GameSurface Session::surface() {
    shell::GameSurface game;
    game.context = this;
    game.place = [](void* context) {
        return session_of(context).match_ ? shell::GamePlace::match : shell::GamePlace::main_menu;
    };
    game.screen = [](void* context) {
        return session_of(context).match_ ? match_screen : front_screen;
    };
    game.match_loaded = [](void* context) { return session_of(context).match_; };
    game.game_menu_shown = [](void* context) { return session_of(context).menu_; };
    game.pause = [](void* context) {
        auto& self = session_of(context);
        self.menu_ = self.match_;
        return self.menu_;
    };
    game.front_picture_size = [](void*) {
        return shell::FrontPictureSize{frame_width, frame_height};
    };
    game.front_buttons_shown = [](void* context) { return !session_of(context).match_; };
    game.front_button_places = [](void*) {
        shell::FrontButtonPlaces places;
        places.library = library_button;
        places.settings = settings_button;
        return places;
    };
    game.match_layout = [](void* context) -> const oa::ui::display_layout::MatchLayout* {
        return &session_of(context).layout_;
    };
    game.match_button_place = [](void*, bool) {
        return oa::ui::display_layout::Rect{
            match_button.x, match_button.y, match_button.width, match_button.height
        };
    };
    game.library_facts = [](void*, shell::LibraryFacts& facts) {
        facts.base_game = "fixture";
        facts.unlisted_name = "Fixture";
    };
    return game;
}

shell::SettingsServices& Session::services_of(void* context) {
    return *session_of(context).services_;
}

shell::LayerWindow Session::window_of(void* context) {
    auto& self = session_of(context);
    auto shown = shell::layer_window(&self.window_);
    shown.menu_scaling = self.settings_.menu_scaling;
    shown.pointer = {static_cast<int32_t>(self.pointer_x_), static_cast<int32_t>(self.pointer_y_)};
    return shown;
}

void Session::fill_library() {
    oa::ui::library::Inputs inputs;
    inputs.in_match = match_;
    inputs.games = oa::ui::oa_layer::library_games(library_);
    shell::LibraryFacts facts;
    layer_->game().library_facts(layer_->game().context, facts);
    std::string note;
    const auto file = facts_.preferences_file ? *facts_.preferences_file
                                              : oa::platform::preferences::default_file();
    const auto folder = shell::own_user_folder(
        facts_.user_folder, facts_.preferences_file, file, preferences_, note
    );
    const auto problems =
        shell::content::fill_library_packages(inputs, folder, {}, facts_.folder, facts);
    if (!problems.empty())
        std::cout << "fixture: packages that were not installed: " << problems << '\n';
    oa::ui::library::refresh(library_.model, std::move(inputs));
    library_.refreshed = true;
    ++library_.model_revision;
}

shell::EngineServices Session::engine() {
    // Every record is filled by the code that serves it to every game.
    shell::EngineServices engine;
    engine.context = this;
    shell::bind_window_services<&Session::window_of>(engine);
    shell::bind_settings_services<&Session::services_of>(engine);
    oa::ui::oa_layer::bind_library_services(engine, &library_);
    engine.games = [](void* context) { return session_of(context).game_services_.games(); };
    return engine;
}

shell::SettingsHost Session::settings_host() {
    shell::SettingsHost host;
    host.context = this;
    host.settings = [](void* context) { return &session_of(context).settings_; };
    host.preferences = [](void* context) { return &session_of(context).preferences_; };
    host.write_preferences = [](void* context) -> std::optional<std::string> {
        auto& self = session_of(context);
        if (!self.facts_.preferences_file)
            return std::nullopt;
        try {
            oa::platform::preferences::save(*self.facts_.preferences_file, self.preferences_);
        } catch (const std::exception& error) {
            return error.what();
        }
        return std::nullopt;
    };
    host.engine = [](void* context) { return session_of(context).engine(); };
    host.game = [](void* context) { return session_of(context).surface(); };
    host.renderer_host = [](void* context) { return &session_of(context).host_; };
    host.apply_render_tier =
        [](void* context, settings::Renderer renderer, settings::HardwareAcceleration) {
            session_of(context).renderer_ = renderer;
        };
    return host;
}

// -- The hooks ------------------------------------------------------------------

bool Session::create() {
    if (!facts_.input_events.empty()) {
        std::ifstream file(facts_.input_events, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file), {}};
        if (const auto opened = shell::automation::open_input_file(text, problem_))
            steps_ = shell::automation::read_input_steps(*opened);
        if (problem_.empty())
            problem_ = steps_.problem;
        if (!problem_.empty())
            return false;
    }
    settings::Inputs inputs;
    if (facts_.preferences_file)
        preferences_ = oa::platform::preferences::load(*facts_.preferences_file);
    settings_ = settings::read_settings(preferences_, inputs, false);
    renderer_ = settings_.renderer;
    if (facts_.battle_renderer != nullptr)
        renderer_ = facts_.battle_renderer->renderer.value_or(renderer_);
    assets_ = fixture_generate_assets();
    profile_ = std::make_unique<Profile>(*assets_);
    layout_ = oa::ui::display_layout::make_match_layout(frame_width, frame_height);
    pixels_.assign(std::size_t{frame_width} * frame_height, 0);
    services_ = std::make_unique<shell::SettingsServices>(settings_host());
    layer_ = std::make_unique<oa::ui::oa_layer::OaLayer>(surface(), engine());
    library_.layer = layer_.get();
    library_.context = this;
    library_.refreshed = false;
    library_.rebuild = [](void* context, oa::ui::oa_layer::LibraryHost&) {
        session_of(context).fill_library();
    };
    library_.prepare = [](void* context, oa::ui::oa_layer::LibraryHost&, bool) {
        session_of(context).fill_library();
    };
    camera_ = std::make_unique<shell::BattleCamera>(camera_adapter());
    try {
        open_window();
    } catch (...) {
        // The shell calls no shutdown for a start that throws.
        shutdown();
        throw;
    }
    return true;
}

void Session::open_window() {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
    video_ = true;
    namespace display_modes = oa::platform::display_modes;
    shell::FrameStartInputs inputs;
    inputs.resolution = display_modes::Size{frame_width, frame_height};
    inputs.fallback = {frame_width, frame_height};
    shell::WindowStartRequest request;
    const auto start = shell::FramePolicy{}.window_start(
        inputs, display_modes::read_display(SDL_GetPrimaryDisplay()), request
    );
    shell::OpenRequest open;
    open.flags = shell::game_window_flags(start.full_screen, false);
    open.host = &host_;
    open.records = facts_.renderer_records;
    window_.open("Open Annihilation: fixture", start, open);
    if (!SDL_HideCursor())
        throw std::runtime_error(std::string("SDL_HideCursor: ") + SDL_GetError());
}

bool Session::receive_input() {
    if (facts_.frame_limit && frame_ >= *facts_.frame_limit)
        return false;
    ++frame_;
    if (next_step_ < steps_.steps.size() && steps_.steps[next_step_].frame == frame_) {
        problem_ =
            devices_.push(window_.window(), window_.renderer(), steps_.steps[next_step_].events);
        ++next_step_;
        if (!problem_.empty())
            return false;
    }
    SDL_Event event{};
    shell::InputEvent input;
    while (window_.poll(event, input, 0)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return false;
        if (window_.take_render(event))
            drop_drawings();
        std::ignore = window_.place_points(input, event);
        take_event(event, input);
    }
    return true;
}

void Session::take_event(SDL_Event& event, const shell::InputEvent& input) {
    const float before_x = pointer_x_;
    const float before_y = pointer_y_;
    if (input.frame) {
        pointer_x_ = static_cast<float>(input.frame->x);
        pointer_y_ = static_cast<float>(input.frame->y);
    }
    // A scripted key does not move the system's own modifiers, which a
    // pointer event's chord is read from.
    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)
        modifiers_ = shell::physical_modifiers(event.key.mod);
    const auto shown = screen_input(event, pointer_x_, pointer_y_);
    if (!shown || layer_->take_input(*shown))
        return;
    if (match_)
        take_match(*shown, input, {pointer_x_ - before_x, pointer_y_ - before_y});
    else
        take_front_end(*shown);
}

void Session::take_front_end(const ScreenInput& input) {
    using oa::ui::oa_layer::FrontButtonAnswer;
    switch (layer_->front_buttons().take_input(input)) {
    case FrontButtonAnswer::open_library:
        oa::ui::oa_layer::open_library(&library_, std::nullopt);
        return;
    case FrontButtonAnswer::open_settings:
        layer_->make_settings_dialog(settings::DialogKind::engine);
        layer_->push_settings(false);
        return;
    case FrontButtonAnswer::taken:
        return;
    case FrontButtonAnswer::none:
        break;
    }
    if (input.kind == ScreenInputKind::pointer_up && inside(door, input.x, input.y))
        start_match();
}

void Session::take_match(
    const ScreenInput& input, const shell::InputEvent& event, const std::array<float, 2>& moved_by
) {
    if (input.kind == ScreenInputKind::key_down && input.key == SDLK_ESCAPE) {
        menu_ = !menu_;
        return;
    }
    if (menu_)
        return;
    using shell::automation::InputKind;
    auto chord = event.chord;
    chord.modifiers |= modifiers_;
    const bool moved = event.kind == InputKind::pointer_move;
    shell::CameraPointer pointer;
    pointer.x = input.x;
    pointer.y = input.y;
    pointer.wheel = event.wheel_turn;
    pointer.moved = moved;
    if (moved) {
        pointer.dx = moved_by[0];
        pointer.dy = moved_by[1];
        camera_->move_pointer(pointer.x, pointer.y);
    }
    const auto* given = moved || event.kind == InputKind::text ? nullptr : &chord;
    if (camera_->take_drag(given, pointer) ||
        camera_->take_middle_pan(given, pointer, inside(battlefield(), input.x, input.y)))
        return;
    if (event.kind == InputKind::wheel)
        std::ignore = camera_->take_wheel(chord, pointer);
}

void Session::start_match() {
    match_ = true;
    menu_ = false;
    keys::ResolveInput input;
    const auto keyboard = keys::KeyboardMap::us();
    input.keyboard = &keyboard;
    camera_->use_layout(keys::resolve(input), input.platform);
    tell_camera();
    camera_->start_battle();
}

void Session::tell_camera() {
    camera_->configure(settings_);
    const auto* choice = facts_.battle_renderer;
    const bool turns = renderer_ == settings::Renderer::full_3d && choice != nullptr &&
                       choice->live.ready != nullptr &&
                       choice->live.ready(choice->live.context, &host_);
    camera_->use_renderer({.turned_drawable = turns, .furthest_zoom = 0.5F});
}

bool Session::step() {
    clock_ns_ += SDL_NS_PER_SECOND / 60;
    layer_->tick();
    if (!match_)
        return true;
    tell_camera();
    shell::CameraFrame frame;
    frame.time_ns = clock_ns_;
    frame.pointer_x = pointer_x_;
    frame.pointer_y = pointer_y_;
    frame.frame_width = frame_width;
    frame.frame_height = frame_height;
    camera_->ease_zoom(frame);
    if (!menu_) {
        std::ignore = camera_->scroll(frame);
        camera_->follow();
    }
    return true;
}

void Session::produce_frame() {
    live_.reset();
    drawn_.reset();
    if (match_)
        draw_match();
    else
        draw_front_end();
    draw_layer();
    present();
}

void Session::drop_drawings() noexcept {
    card_.close();
    if (facts_.battle_renderer != nullptr && facts_.battle_renderer->live.release != nullptr)
        facts_.battle_renderer->live.release(facts_.battle_renderer->live.context);
    if (layer_)
        layer_->destroy_textures();
    texture_.reset();
    cursor_.reset();
}

void Session::shutdown() {
    if (facts_.battle_renderer != nullptr && facts_.battle_renderer->live.forget != nullptr)
        facts_.battle_renderer->live.forget(facts_.battle_renderer->live.context);
    drop_drawings();
    if (host_.renderer() != nullptr)
        host_.finish_records();
    host_.close();
    window_.detach_reader();
    window_.close();
    layer_.reset();
    services_.reset();
    if (std::exchange(video_, false))
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    if (SDL_WasInit(0) == 0)
        SDL_Quit();
}

// -- A frame --------------------------------------------------------------------

kit::Rect Session::battlefield() const {
    return {
        layout_.battlefield_x(),
        layout_.battlefield_y(),
        layout_.battlefield_width(),
        layout_.battlefield_height()
    };
}

Picture Session::part(const kit::Rect& area) {
    constexpr int32_t pitch = frame_width * word_bytes;
    return {
        drawing::pixel_at(pixels_.data(), pitch, area.x, area.y), pitch, area.width, area.height
    };
}

void Session::fill(const kit::Rect& area, Ink ink) {
    const auto& rules = profile_->rules();
    const auto word = word_of(rules.colours(rules.context, oa::present::PictureUse::panel, 0), ink);
    const auto target = part(area);
    for (int32_t y = 0; y < target.height; ++y)
        std::fill_n(drawing::pixel_at(target.pixels, target.pitch, 0, y), target.width, word);
}

void Session::draw_front_end() {
    fill({0, 0, frame_width, frame_height}, ink_front);
    fill(door, ink_door);
}

void Session::draw_match() {
    fill({0, 0, frame_width, frame_height}, ink_panel);
    draw_battle(part(battlefield()));
    draw_radar();
    if (menu_)
        fill(match_menu, ink_door);
}

void Session::draw_battle(Picture target) {
    std::ignore = camera_->settle(false, false, false);
    const auto view = camera_->view_camera();
    fixture_plan_frame(
        *profile_, {view[0], view[1], target.width, target.height, camera_->zoom()}, plan_
    );
    if (camera_->turned() && draw_turned(target))
        return;
    if (renderer_ == settings::Renderer::full_3d && !card_refused_ && draw_on_card(target))
        return;
    fixture_replay_frame(plan_, profile_->rules(), target);
}

bool Session::draw_on_card(Picture target) {
    const auto refused = [&](const std::string& reason) {
        std::cout << "fixture: the card did not draw the battle: " << reason << '\n';
        card_.close();
        card_refused_ = true;
        return false;
    };
    if (!card_.is_open()) {
        const bool software =
            host_.facts().renderer == oa::platform::render_probe::software_renderer;
        const auto opened = card_.open(host_.renderer(), host_.texture_limit(), software, {});
        if (opened.stop != shell::CardStop::none)
            return refused(opened.reason);
    }
    shell::CardView view;
    view.frame = &plan_;
    view.profile = &profile_->rules();
    view.match = match_number;
    view.width = view.view_width = target.width;
    view.height = view.view_height = target.height;
    view.zoom = plan_.view.scale;
    view.supersample = static_cast<uint32_t>(settings_.anti_aliasing);
    view.camera_x = plan_.view.camera_x;
    view.camera_y = plan_.view.camera_y;
    const auto result = card_.draw(view);
    if (result.stop != shell::CardStop::none)
        return refused(result.reason);
    auto words = room_for(target);
    if (const auto problem = card_.read_back(words); !problem.empty())
        return refused(problem);
    drawn_ = card_.counts();
    lay_down(target, words);
    return true;
}

bool Session::draw_turned(Picture target) {
    const auto& live = facts_.battle_renderer->live;
    camera_->settle_turn();
    auto& state = camera_->state();
    const auto through = live.prepare(
        live.context,
        {.terrain = profile_->rules().terrain,
         .pose = camera_->pose(),
         .corner = camera_->view_place(),
         .zoom = camera_->zoom(),
         .width = target.width,
         .height = target.height,
         .pivot_held = state.pivot_held,
         .pivot_height = state.view.focus_y}
    );
    if (!through)
        return false;
    state.pivot_held = true;
    camera_->note_drawn(through->view, through->projection);
    shell::LiveView view;
    view.frame = &plan_;
    view.profile = &profile_->rules();
    view.match = match_number;
    view.camera = *through;
    view.zoom = camera_->zoom();
    view.width = target.width;
    view.height = target.height;
    view.tick = static_cast<uint32_t>(frame_);
    view.supersample = static_cast<uint32_t>(settings_.anti_aliasing);
    view.name = "fixture";
    auto words = room_for(target);
    shell::LiveCounts counts;
    std::string reason;
    if (live.draw(live.context, view, words, counts, reason) != shell::LiveStop::none) {
        std::cout << "fixture: the turned view was not drawn: " << reason << '\n';
        camera_->refuse_turn();
        return false;
    }
    live_ = counts;
    lay_down(target, words);
    return true;
}

void Session::draw_radar() {
    const auto& rules = profile_->rules();
    const auto colours = rules.colours(rules.context, oa::present::PictureUse::terrain, 0);
    const auto panel = part({0, 0, radar_side, radar_side});
    radar_ = drawing::place_radar_picture(
        *rules.minimap,
        map_cells_x * cell_pixels,
        map_cells_y * cell_pixels,
        radar_side,
        radar_side,
        [&](const auto& picture, const drawing::RadarFit& shown, const drawing::RadarFit& fit) {
            for (int32_t y = 0; y < fit.height; ++y)
                for (int32_t x = 0; x < fit.width; ++x) {
                    const auto from = (shown.y + y * shown.height / fit.height) * picture.stride +
                                      shown.x + x * shown.width / fit.width;
                    *drawing::pixel_at(panel.pixels, panel.pitch, fit.x + x, fit.y + y) =
                        word_of(colours, picture.indices[static_cast<std::size_t>(from)]);
                }
        }
    );
    for (const auto& tower : towers) {
        constexpr int32_t mark = 5;
        fill(
            {radar_.x + tower.x * radar_.width / (map_cells_x * cell_pixels) - mark / 2,
             radar_.y + tower.z * radar_.height / (map_cells_y * cell_pixels) - mark / 2,
             mark,
             mark},
            tower.team == 0 ? ink_red : ink_blue
        );
    }
}

void Session::draw_layer() {
    kit::artless::Surface picture;
    picture.width = frame_width;
    picture.height = frame_height;
    picture.rgb.resize(pixels_.size() * 3);
    for (std::size_t at = 0; at < pixels_.size(); ++at)
        for (std::size_t channel = 0; channel < 3; ++channel)
            picture.rgb[at * 3 + channel] = static_cast<uint8_t>(pixels_[at] >> (16 - 8 * channel));
    if (match_) {
        layer_->compose_match(picture);
    } else {
        layer_->front_buttons().draw(&picture);
        layer_->darken_front_end(picture);
    }
    for (std::size_t at = 0; at < pixels_.size(); ++at)
        pixels_[at] = 0xff000000U | uint32_t{picture.rgb[at * 3]} << 16 |
                      uint32_t{picture.rgb[at * 3 + 1]} << 8 | picture.rgb[at * 3 + 2];
}

void Session::draw_cursor() {
    const auto& rules = profile_->rules();
    const auto picture = rules.cursors->frame(rules.cursors->context, oa::present::shown_cursor, 0);
    const auto colours = rules.colours(rules.context, oa::present::PictureUse::cursor, 0);
    std::vector<uint32_t> words(
        static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height)
    );
    const int32_t pitch = picture.width * word_bytes;
    Picture arrow{words.data(), pitch, picture.width, picture.height};
    drawing::paint_cursor(
        arrow,
        drawing::Plane<const uint8_t>{
            picture.indices.data(), picture.width, picture.width, picture.height
        },
        0,
        0,
        [&](uint32_t* out, uint8_t index) {
            if (index != picture.key)
                *out = word_of(colours, index);
        }
    );
    std::ignore = cursor_.ensure(
        window_.renderer(),
        SDL_PIXELFORMAT_ARGB8888,
        picture.width,
        picture.height,
        host_.texture_limit(),
        SDL_BLENDMODE_BLEND
    );
    cursor_.update(reinterpret_cast<const uint8_t*>(words.data()), pitch, word_bytes);
    const SDL_FRect place{
        std::floor(pointer_x_) - static_cast<float>(picture.hot_x),
        std::floor(pointer_y_) - static_cast<float>(picture.hot_y),
        static_cast<float>(picture.width),
        static_cast<float>(picture.height)
    };
    cursor_.draw(window_.renderer(), nullptr, &place);
}

void Session::present() {
    host_.service();
    auto* renderer = window_.renderer();
    std::ignore = texture_.ensure(
        renderer,
        SDL_PIXELFORMAT_XRGB8888,
        frame_width,
        frame_height,
        host_.texture_limit(),
        SDL_BLENDMODE_NONE
    );
    texture_.update(
        reinterpret_cast<const uint8_t*>(pixels_.data()), frame_width * word_bytes, word_bytes
    );
    if (!window_.set_presented_frame(settings_.menu_scaling, frame_width, frame_height))
        throw std::runtime_error(std::string("SDL logical presentation: ") + SDL_GetError());
    window_.draw_presented_frame(texture_, SDL_SCALEMODE_NEAREST, nullptr, true);
    SDL_FRect placed{};
    if (!match_ && SDL_GetRenderLogicalPresentationRect(renderer, &placed)) {
        // The layer draws in the window's own pixels, so the frame's
        // presentation is set aside for it.
        if (!SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED))
            shell::throw_present_error("SDL logical presentation");
        layer_->present(&placed);
        if (!shell::set_frame_presentation(
                renderer, settings_.menu_scaling, frame_width, frame_height
            ))
            shell::throw_present_error("SDL logical presentation");
    }
    draw_cursor();
    const bool last = facts_.frame_limit && frame_ >= *facts_.frame_limit;
    if (last && !facts_.snapshot.empty()) {
        const auto words = window_.read_back();
        if (!oa::present::output::write_ppm_snapshot(
                facts_.snapshot,
                static_cast<const uint8_t*>(words->pixels),
                static_cast<std::size_t>(words->pitch),
                words->w,
                words->h,
                oa::present::output::SnapshotFormat::xrgb8888
            ))
            throw std::runtime_error("The snapshot could not be written.");
    }
    if (!SDL_RenderPresent(renderer))
        throw std::runtime_error(std::string("SDL_RenderPresent: ") + SDL_GetError());
    host_.note_presented_frame(0);
    if (last)
        report();
    if (!facts_.frame_limit)
        SDL_DelayNS(SDL_NS_PER_SECOND / 60);
}

void Session::report() const {
    const auto& pose = camera_->pose();
    std::cout << "fixture: place " << (match_ ? "match" : "front end") << ", renderer "
              << settings::renderer_info(renderer_).word << ", zoom " << camera_->zoom()
              << ", turn " << pose.yaw_degrees << ' ' << pose.pitch_degrees << '\n';
    if (live_)
        std::cout << "fixture: turned view: " << live_->ground << " ground triangles, "
                  << live_->models << " models, " << live_->lines << " lines, " << live_->particles
                  << " particles, " << live_->supersample << " samples along a pixel"
                  << (live_->by_processor ? ", by the processor" : "") << '\n';
    else if (drawn_)
        std::cout << "fixture: view from above: " << drawn_->terrain << " ground quads, "
                  << drawn_->meshes << " models, " << plan_.lines.size() << " lines, "
                  << drawn_->supersample << " samples along a pixel, by the card\n";
    else if (match_)
        std::cout << "fixture: unturned view: " << plan_.meshes.size() << " models, "
                  << plan_.lines.size() << " lines, by the fixture's rasteriser\n";
    if (const auto* top = layer_->top()) {
        const auto placed = layer_->placement_of(top->name());
        std::cout << "fixture: layer screen " << top->name() << " at " << placed.shown.x << ' '
                  << placed.shown.y << ' ' << placed.shown.width << ' ' << placed.shown.height
                  << ", " << placed.scale_percent << "%\n";
    }
    if (layer_->find(oa::ui::oa_layer::library_screen_name) != nullptr) {
        const auto& model = library_.model;
        const auto& games = model.inputs.games;
        std::cout << "fixture: library: playing " << games.running.name << " and "
                  << std::ranges::count_if(games.rows, [](const auto& row) { return row.playing; })
                  << " of the four games, installed";
        for (const auto& package : model.inputs.installed)
            std::cout << ' ' << package.key;
        std::cout << ", " << model.visible.size() << " rows, search '" << model.query << "'\n";
    }
    std::cout << "fixture: text input " << (SDL_TextInputActive(window_.window()) ? "on" : "off")
              << '\n';
    if (match_)
        std::cout << "fixture: radar at " << radar_.x << ' ' << radar_.y << ' ' << radar_.width
                  << ' ' << radar_.height << '\n';
    const auto& reads = profile_->reads();
    std::cout << "fixture: rules read: colours " << reads.colours << ", teams " << reads.teams
              << ", cursors " << reads.cursors << ", radar " << reads.radar << '\n'
              << std::flush;
}

} // namespace oa::fixture_game
