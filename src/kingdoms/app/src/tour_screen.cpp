// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "tour_screen.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace {

namespace first_run = oa::ui::first_run;
namespace kit = oa::ui::kit;
namespace languages = oa::data::languages;
namespace layout = oa::ui::display_layout;
namespace oa_layer = oa::ui::oa_layer;
using oa::app::ScreenInputKind;
using oa_layer::LayerAnswer;

/// The time between two pictures of Start playing's pulse, in milliseconds.
/// The step covers the window, so it is not drawn on every frame.
constexpr uint32_t pulse_frame_ms = 33;

/// Looks one of the sample Library's words up, as the Library itself does.
///
/// @param word the word, in English
/// @return the word in the language shown
std::string_view sample_word(void* /*context*/, std::string_view word) {
    return languages::interface_text(word);
}

/// Returns the points that cover a run of window pixels, a last part of a
/// point with them, so that the dim reaches the window's edges.
///
/// @param pixels how many pixels
/// @param scale_percent the scale the points are drawn at, in percent
/// @return the points
int32_t points_covering(int32_t pixels, int32_t scale_percent) noexcept {
    const int32_t whole = kit::to_points({pixels, 0}, scale_percent).x;
    return kit::to_canvas({0, 0, whole, 0}, scale_percent).width < pixels ? whole + 1 : whole;
}

/// Returns the frame the tour lays out in: the layer's room, at the setup's
/// own scale.
///
/// @param view what it is placed on
/// @return the frame, from the room's top left
kit::Frame frame_for(const oa_layer::LayerView& view) noexcept {
    kit::Viewport room;
    room.width = std::max(view.room.width, 0);
    room.height = std::max(view.room.height, 0);
    room.scale_percent = view.scale_percent;
    kit::Frame frame = first_run::setup_frame(room, view.interface_percent);
    frame.area = {
        0,
        0,
        points_covering(room.width, frame.scale_percent),
        points_covering(room.height, frame.scale_percent)
    };
    frame.reduced_motion = view.frame.reduced_motion;
    return frame;
}

/// Returns a menu button's place in the tour's points.
///
/// @param placed where the tour shows
/// @param window the button, in window pixels
/// @return the points that cover it; empty without the button
kit::Rect
button_points(const oa_layer::LayerPlacement& placed, const layout::Rect& window) noexcept {
    if (window.width <= 0 || window.height <= 0)
        return {};
    const int32_t percent = placed.scale_percent;
    const int32_t left = window.x - placed.shown.x;
    const int32_t top = window.y - placed.shown.y;
    const kit::Point from = kit::to_points({left, top}, percent);
    return {
        from.x,
        from.y,
        points_covering(left + window.width, percent) - from.x,
        points_covering(top + window.height, percent) - from.y
    };
}

/// Tells whether two rectangles are the same.
bool same(const kit::Rect& left, const kit::Rect& right) noexcept {
    return left.x == right.x && left.y == right.y && left.width == right.width &&
           left.height == right.height;
}

} // namespace

TourScreen::TourScreen(const oa_layer::OaLayer& layer, Host host, bool online_on)
    : layer_(layer), host_(std::move(host)), ticked_(host_.now()) {
    auto& model = session_.model;
    model.walk = first_run::Walk::tour;
    model.leave = first_run::Leave::skip;
    model.step = first_run::Step::online;
    model.online_on = online_on;
    model.sample_game = oa::ui::library::GameSlot::kingdoms;
    model.sample_text = oa::ui::library::TextHooks{nullptr, sample_word};
}

oa_layer::LayerPlacement TourScreen::placement(const oa_layer::LayerView& view) const {
    const kit::Frame frame = frame_for(view);
    if (view.match || frame.area.width <= 0 || frame.area.height <= 0)
        return {};
    const kit::Rect drawn = kit::to_canvas(frame.area, frame.scale_percent);
    oa_layer::LayerPlacement placed;
    placed.shown = {view.room.x, view.room.y, drawn.width, drawn.height};
    placed.points_width = frame.area.width;
    placed.points_height = frame.area.height;
    placed.scale_percent = frame.scale_percent;
    return placed;
}

void TourScreen::lay_out(const oa_layer::LayerView& view) {
    const auto placed = placement(view);
    if (placed.points_width <= 0)
        return;
    const kit::Frame frame = frame_for(view);
    const auto windows = layer_.menu_button_windows();
    const kit::Rect library = button_points(placed, windows.library);
    const kit::Rect settings = button_points(placed, windows.settings);
    const auto& language = languages::interface_language();
    const bool windowed = host_.windowed();
    auto& model = session_.model;
    if (revision_ != 0 && same(frame.area, frame_.area) &&
        frame.scale_percent == frame_.scale_percent && frame.size_class == frame_.size_class &&
        same(library, model.library_button) && same(settings, model.settings_button) &&
        windowed == model.windowed && model.sample_own == language.endonym &&
        fonts_ == layer_.screen_fonts(frame.size_class))
        return;
    frame_ = frame;
    model.library_button = library;
    model.settings_button = settings;
    model.windowed = windowed;
    model.sample_own = language.endonym;
    model.sample_english = language.english_name;
    lay_out_step();
}

void TourScreen::lay_out_step() {
    fonts_ = layer_.screen_fonts(frame_.size_class);
    scene_ = first_run::lay_out(session_, frame_, fonts_);
    first_run::ensure_focus(session_, scene_.list, layer_.always_show_focus());
    waited_ms_ = 0;
    ++revision_;
}

void TourScreen::draw(const kit::Canvas& canvas) const {
    first_run::draw(canvas, scene_, session_);
}

const kit::Fonts* TourScreen::drawing_fonts() const {
    return layer_.screen_fonts(frame_.size_class);
}

LayerAnswer
TourScreen::pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) {
    auto phase = first_run::PointerKind::move;
    if (kind != ScreenInputKind::pointer_move) {
        if (button != SDL_BUTTON_LEFT)
            return LayerAnswer::none;
        phase = kind == ScreenInputKind::pointer_down ? first_run::PointerKind::down
                                                      : first_run::PointerKind::up;
    }
    return take(first_run::pointer(session_, scene_, phase, at, finger_reach));
}

LayerAnswer TourScreen::key(kit::Key pressed, uint32_t /*sdl_key*/) {
    return take(first_run::key(session_, scene_, pressed));
}

LayerAnswer TourScreen::wheel(kit::Point /*at*/, float notches) {
    return take(first_run::wheel(session_, scene_, notches));
}

LayerAnswer TourScreen::tick() {
    const uint32_t now = host_.now();
    const uint32_t elapsed = now - std::exchange(ticked_, now);
    first_run::tick(session_, elapsed);
    waited_ms_ += elapsed;
    if (step() != first_run::Step::buttons || waited_ms_ < pulse_frame_ms)
        return LayerAnswer::none;
    lay_out_step();
    return LayerAnswer::redraw;
}

LayerAnswer TourScreen::take(const first_run::Outcome& outcome) {
    auto& model = session_.model;
    const auto step_to = [&](first_run::Step next) {
        model.step = next;
        session_.focus_ready = false;
        lay_out_step();
        return LayerAnswer::redraw;
    };
    const auto end = [this] {
        host_.finish();
        return LayerAnswer::close;
    };
    switch (outcome.ask) {
    case first_run::Ask::skip:
        return end();
    case first_run::Ask::back:
        if (const auto before = first_run::step_before(model.step, model.walk))
            return step_to(*before);
        return LayerAnswer::none;
    case first_run::Ask::advance:
        if (model.step == first_run::Step::online)
            host_.choose_online(model.online_on);
        if (const auto after = first_run::step_after(model.step, model.walk))
            return step_to(*after);
        return end();
    default:
        if (!outcome.redraw && outcome.ask == first_run::Ask::none)
            return LayerAnswer::none;
        lay_out_step();
        return LayerAnswer::redraw;
    }
}

} // namespace oa::kingdoms::app
