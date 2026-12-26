// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/oa_layer/first_run_screen.hpp"

#include "oa/app/content/updates.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace oa::ui::oa_layer {

namespace first_run = oa::ui::first_run;
namespace kit = oa::ui::kit;
namespace languages = oa::data::languages;
namespace layout = oa::ui::display_layout;
using oa::app::ScreenInputKind;

namespace {

/// The most time one tick moves the carousel and the pulse on, in
/// milliseconds, however long the game stood still.
constexpr uint64_t kLongestTick = 1000;

/// Looks one of the sample Library's words up, as the Library itself does.
///
/// @param english the word, in English
/// @return the word in the language shown
std::string_view sample_word(void* /*context*/, std::string_view english) {
    return languages::interface_text(english);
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

/// Returns the frame a step is laid out in: the layer's room at the setup's
/// own scale, or the match gallery's.
///
/// @param view what the screen is placed on
/// @return the frame, from its own top left; empty when it cannot be placed
kit::Frame frame_for(const LayerView& view) noexcept {
    if (view.match) {
        if (view.match_layout == nullptr)
            return {};
        kit::Frame frame = OaLayer::match_gallery(*view.match_layout, view.interface_percent);
        frame.area.x = 0;
        frame.area.y = 0;
        return frame;
    }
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

/// Returns a menu button's place in the setup's points.
///
/// @param placed where the setup shows
/// @param window the button, in window pixels
/// @return the points that cover it; empty without the button
kit::Rect button_points(const LayerPlacement& placed, const layout::Rect& window) noexcept {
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
///
/// @param left a rectangle
/// @param right a rectangle
/// @return true when they are
bool same_rect(const kit::Rect& left, const kit::Rect& right) noexcept {
    return left.x == right.x && left.y == right.y && left.width == right.width &&
           left.height == right.height;
}

/// Puts a value in its place.
///
/// @param[in,out] kept what is shown
/// @param value what is to be shown
/// @return true when it is another
template <typename Kept, typename Value>
bool replace(Kept& kept, const Value& value) {
    if (kept == value)
        return false;
    kept = value;
    return true;
}

} // namespace

FirstRunScreen::FirstRunScreen(const OaLayer& layer, first_run::Model opening, Host host)
    : layer_(layer), host_(std::move(host)), ticked_(now()) {
    session_.model = std::move(opening);
    online_kept_ = session_.model.online_on;
    session_.by_keys = session_.model.opened_by_key;
    session_.model.sample_text = oa::ui::library::TextHooks{nullptr, sample_word};
    session_.model.sample_games = oa::ui::game_switch::current_games();
    session_.model.sample_engine = oa::app::content::this_engine_rules().engine;
}

uint64_t FirstRunScreen::now() const {
    return host_.now ? host_.now() : SDL_GetTicks();
}

LayerPlacement FirstRunScreen::placement(const LayerView& view) const {
    const kit::Frame frame = frame_for(view);
    if (frame.area.width <= 0 || frame.area.height <= 0)
        return {};
    const kit::Rect drawn = kit::to_canvas(frame.area, frame.scale_percent);
    LayerPlacement placed;
    placed.shown = {view.room.x, view.room.y, drawn.width, drawn.height};
    if (view.match) {
        const layout::Rect safe = OaLayer::match_safe_area(*view.match_layout);
        placed.shown.x = safe.x + (safe.width - drawn.width) / 2;
        placed.shown.y = safe.y + (safe.height - drawn.height) / 2;
    }
    placed.points_width = frame.area.width;
    placed.points_height = frame.area.height;
    placed.scale_percent = frame.scale_percent;
    return placed;
}

void FirstRunScreen::lay_out(const LayerView& view) {
    const kit::Frame frame = frame_for(view);
    if (frame.area.width <= 0 || frame.area.height <= 0)
        return;
    const bool frame_same = same_rect(frame.area, frame_.area) &&
                            frame.size_class == frame_.size_class &&
                            frame.scale_percent == frame_.scale_percent;
    frame_ = frame;
    const bool moved = refill(view);
    if (revision_ == 0 || !frame_same || moved || step() != laid_step_ || fonts_ != drawing_fonts())
        relayout();
    if (host_.laid_out)
        host_.laid_out(step());
}

bool FirstRunScreen::refill(const LayerView& view) {
    bool changed = host_.fill && host_.fill(session_);
    auto& model = session_.model;
    const LayerPlacement placed = placement(view);
    const auto windows = layer_.menu_button_windows();
    const auto place = [&changed](kit::Rect& kept, const kit::Rect& button) {
        changed = changed || !same_rect(kept, button);
        kept = button;
    };
    place(model.library_button, button_points(placed, windows.library));
    place(model.settings_button, button_points(placed, windows.settings));
    const auto& language = languages::interface_language();
    changed |= replace(model.sample_own, language.endonym);
    changed |= replace(model.sample_english, language.english_name);
    // The window's own title bar names the game; full screen has none.
    SDL_Window* window = layer_.host_window();
    changed |= replace(
        model.windowed,
        window != nullptr && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0
    );
    return changed;
}

void FirstRunScreen::relayout() {
    if (frame_.area.width <= 0 || frame_.area.height <= 0)
        return;
    fonts_ = drawing_fonts();
    scene_ = first_run::lay_out(session_, frame_, fonts_);
    first_run::ensure_focus(session_, scene_.list, layer_.always_show_focus());
    laid_step_ = step();
    waited_ms_ = 0;
    ++revision_;
}

void FirstRunScreen::refresh() {
    if (refill(layer_.view()))
        relayout();
}

void FirstRunScreen::draw(const kit::Canvas& canvas) const {
    if (host_.prepare_fonts)
        host_.prepare_fonts(session_);
    first_run::draw(canvas, scene_, session_);
}

const kit::Fonts* FirstRunScreen::drawing_fonts() const {
    return layer_.screen_fonts(frame_.size_class);
}

LayerAnswer
FirstRunScreen::pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) {
    return pointer_with_clicks(kind, button, at, finger_reach, 1);
}

LayerAnswer FirstRunScreen::pointer_with_clicks(
    ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach, uint8_t clicks
) {
    auto phase = first_run::PointerKind::move;
    if (kind != ScreenInputKind::pointer_move) {
        if (button != SDL_BUTTON_LEFT) {
            if (!first_run::stop_copy_continue(session_))
                return LayerAnswer::none;
            relayout();
            return LayerAnswer::redraw;
        }
        phase = kind == ScreenInputKind::pointer_down ? first_run::PointerKind::down
                                                      : first_run::PointerKind::up;
    }
    return take(first_run::pointer(session_, scene_, phase, at, finger_reach, clicks));
}

LayerAnswer FirstRunScreen::key(kit::Key pressed, uint32_t /*sdl_key*/) {
    return take(first_run::key(session_, scene_, pressed));
}

LayerAnswer FirstRunScreen::pad_action(oa::ui::pad_controls::Action action) {
    if (step() != first_run::Step::language && step() != first_run::Step::game)
        return LayerAnswer::pass;
    if (action == oa::ui::pad_controls::Action::focus_next)
        return take(first_run::key(session_, scene_, kit::Key::right));
    if (action == oa::ui::pad_controls::Action::focus_previous)
        return take(first_run::key(session_, scene_, kit::Key::left));
    return LayerAnswer::pass;
}

LayerAnswer FirstRunScreen::wheel(kit::Point /*at*/, float notches) {
    return take(first_run::wheel(session_, scene_, notches));
}

LayerAnswer FirstRunScreen::tick() {
    const uint64_t clock = now();
    const uint64_t gap = clock > ticked_ ? clock - ticked_ : 0;
    ticked_ = clock;
    const auto elapsed = static_cast<uint32_t>(std::min(gap, kLongestTick));
    const uint32_t slide_before = session_.carousel.elapsed_ms;
    const int32_t continue_before = session_.copy_continue_ms;
    first_run::tick(session_, elapsed);
    waited_ms_ += elapsed;
    if (step() == first_run::Step::copying && session_.copy_continue_ms == 0) {
        session_.copy_continue_ms = -1;
        session_.copy_continue_stopped = true;
        first_run::Outcome pressed;
        pressed.ask = first_run::Ask::advance;
        return take(pressed, true);
    }
    bool changed = session_.carousel.elapsed_ms != slide_before ||
                   session_.copy_continue_ms != continue_before ||
                   first_run::moves_by_itself(session_);
    changed |= refill(layer_.view());
    changed |=
        step() == first_run::Step::buttons && elapsed > 0 && waited_ms_ >= host_.pulse_frame_ms;
    changed |= replace(
        session_.model.controller,
        SDL_WasInit(SDL_INIT_GAMEPAD) == SDL_INIT_GAMEPAD && SDL_HasGamepad()
    );
    if (!changed)
        return LayerAnswer::none;
    relayout();
    return LayerAnswer::redraw;
}

void FirstRunScreen::close(bool /*by_key*/) {
    if (host_.closed)
        host_.closed();
}

void FirstRunScreen::move_to(first_run::Step next, bool back) {
    session_.model.step = next;
    session_.focus_ready = false;
    if (host_.entered)
        host_.entered(session_, back);
}

bool FirstRunScreen::advance() {
    auto& model = session_.model;
    if (model.step == first_run::Step::online) {
        if (replace(online_kept_, model.online_on))
            host_.choose_online(model.online_on);
    } else if (
        model.step != first_run::Step::buttons && host_.leave_step && !host_.leave_step(session_)
    )
        return false;
    const auto next = first_run::step_after(model.step, model.walk);
    if (next)
        move_to(*next, false);
    else
        host_.finish();
    return !next;
}

LayerAnswer FirstRunScreen::take(const first_run::Outcome& outcome, bool automatic) {
    if (outcome.pass)
        return LayerAnswer::pass;
    if (outcome.ask == first_run::Ask::none && !outcome.redraw)
        return LayerAnswer::none;
    const auto played = layer_.sounds_played();
    switch (outcome.ask) {
    case first_run::Ask::none:
        break;
    case first_run::Ask::back:
        if (const auto before = first_run::step_before(step(), session_.model.walk))
            move_to(*before, true);
        break;
    case first_run::Ask::advance:
        if (advance()) {
            if (!automatic && played == layer_.sounds_played())
                layer_.play_sound(oa::app::LayerSound::accept);
            return LayerAnswer::close;
        }
        break;
    default:
        if (host_.ask)
            host_.ask(session_, outcome);
        if (outcome.ask == first_run::Ask::skip)
            host_.finish();
        if (outcome.ask == first_run::Ask::skip || outcome.ask == first_run::Ask::quit) {
            if (played == layer_.sounds_played())
                layer_.play_sound(oa::app::LayerSound::cancel);
            return LayerAnswer::close;
        }
        break;
    }
    if (!automatic && outcome.ask != first_run::Ask::none && played == layer_.sounds_played())
        layer_.play_sound(oa::app::LayerSound::press);
    refill(layer_.view());
    relayout();
    return LayerAnswer::redraw;
}

} // namespace oa::ui::oa_layer
