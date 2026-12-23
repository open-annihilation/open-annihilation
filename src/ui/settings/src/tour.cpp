// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The welcome tour over the main menu. Its steps, their words and their
// input are oa/ui/first_run; here they are placed over the menu, whose
// buttons they point at.
#include "oa/ui/settings/settings.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace oa::ui::settings {

namespace {

/// The time between two pictures of Start playing's pulse, in milliseconds.
/// The step covers the window, so it is not drawn on every frame.
constexpr uint32_t pulse_frame_ms = 33;

/// Looks one of the sample Library's words up, as the Library itself does.
///
/// @param word the word, in English
/// @return the word in the language shown
std::string_view sample_word(void* /*context*/, std::string_view word) {
    return oa::data::languages::interface_text(word);
}

/// Returns the first point past a run of canvas pixels.
///
/// @param pixels how many pixels
/// @param scale_percent the scale the points are drawn at, in percent
/// @return the points that cover them
int points_covering(int pixels, int scale_percent) noexcept {
    const kit::Point whole = kit::to_points({pixels, 0}, scale_percent);
    return kit::to_canvas({0, 0, whole.x, 0}, scale_percent).width < pixels ? whole.x + 1 : whole.x;
}

/// Tells whether two places are the same.
///
/// @param left a place
/// @param right a place
/// @return true when the menu shows at the same place in both
bool same_place(const TourPlace& left, const TourPlace& right) noexcept {
    return left.menu.x == right.menu.x && left.menu.y == right.menu.y &&
           left.menu.width == right.menu.width && left.menu.height == right.menu.height &&
           left.size.x == right.size.x && left.size.y == right.size.y &&
           left.windowed == right.windowed && left.game == right.game;
}

} // namespace

void Overlay::open_tour(const TourPlace& place, bool online_on) {
    show_menu();
    screen_ = {};
    screen_.id = "oa_first_run";
    screen_.tone = menu_.tone;
    tour_answer_ = {};
    auto& tour = tour_.emplace();
    tour.place = place;
    auto& model = tour.session.model;
    model.walk = first_run::Walk::tour;
    model.leave = first_run::Leave::skip;
    model.step = first_run::Step::online;
    model.online_on = online_on;
    place_tour_step();
}

bool Overlay::place_tour(const TourPlace& place) {
    if (!tour_ || same_place(tour_->place, place))
        return false;
    tour_->place = place;
    place_tour_step();
    return true;
}

kit::Rect Overlay::tour_button(std::string_view id) const {
    const auto& place = tour_->place;
    if (place.size.x <= 0 || place.size.y <= 0)
        return {};
    for (int index = 0; index < menu_.control_count; ++index) {
        const auto& control = menu_.controls[index];
        if (id != control.id)
            continue;
        const int side = control.drawn_width;
        const int left = control.x + (control.width - side) / 2;
        const int top = control.y + (control.height - side) / 2;
        const auto across = [&](int x) { return x * place.menu.width / place.size.x; };
        const auto down = [&](int y) { return y * place.menu.height / place.size.y; };
        const int percent = canvas_.scale_percent;
        const kit::Point from = kit::to_points(
            {place.menu.x + across(left) - place_.x, place.menu.y + down(top) - place_.y}, percent
        );
        const kit::Point past{
            points_covering(place.menu.x + across(left + side) - place_.x, percent),
            points_covering(place.menu.y + down(top + side) - place_.y, percent)
        };
        return {from.x, from.y, past.x - from.x, past.y - from.y};
    }
    return {};
}

void Overlay::place_tour_step() {
    measure();
    room_ = first_run::setup_frame(canvas_, display_.interface_percent);
    canvas_.scale_percent = room_.scale_percent;
    const auto& safe = canvas_.safe;
    place_ = {
        safe.left,
        safe.top,
        std::max(canvas_.width - safe.left - safe.right, 0),
        std::max(canvas_.height - safe.top - safe.bottom, 0)
    };
    // A last part of a point is filled too, so the dim reaches the edges.
    room_.area = {
        0,
        0,
        points_covering(place_.width, canvas_.scale_percent),
        points_covering(place_.height, canvas_.scale_percent)
    };
    auto& model = tour_->session.model;
    const auto& language = oa::data::languages::interface_language();
    model.sample_game = tour_->place.game;
    model.sample_own = language.endonym;
    model.sample_english = language.english_name;
    model.sample_text = library::TextHooks{nullptr, sample_word};
    model.windowed = tour_->place.windowed;
    model.library_button = tour_button("library");
    model.settings_button = tour_button("settings");
    lay_out_tour();
    note_dialog();
}

void Overlay::lay_out_tour() {
    kit::Fonts fonts;
    fonts.modern = fonts_.get();
    fonts.size_class = room_.size_class;
    tour_->scene = first_run::lay_out(tour_->session, room_, &fonts);
    first_run::ensure_focus(tour_->session, tour_->scene.list);
    list_ = tour_->scene.list;
    tour_->waited_ms = 0;
    ++revision_;
}

void Overlay::tick_tour(uint32_t elapsed_ms) {
    if (!tour_)
        return;
    first_run::tick(tour_->session, elapsed_ms);
    tour_->waited_ms += elapsed_ms;
    if (tour_over_menu() && tour_->waited_ms >= pulse_frame_ms)
        lay_out_tour();
}

std::optional<first_run::Step> Overlay::tour_step() const noexcept {
    return tour_ ? std::optional(tour_->session.model.step) : std::nullopt;
}

TourAnswer Overlay::take_tour_answer() noexcept {
    return std::exchange(tour_answer_, {});
}

bool Overlay::take_tour_request() noexcept {
    return std::exchange(tour_request_, false);
}

bool Overlay::take_tour(const first_run::Outcome& outcome) {
    auto& session = tour_->session;
    auto& model = session.model;
    const auto step_to = [&](first_run::Step step) {
        model.step = step;
        session.focus_ready = false;
        place_tour_step();
    };
    switch (outcome.ask) {
    case first_run::Ask::skip:
        tour_answer_.finished = true;
        show_menu();
        return true;
    case first_run::Ask::back:
        if (const auto before = first_run::step_before(model.step, model.walk))
            step_to(*before);
        return true;
    case first_run::Ask::advance:
        if (model.step == first_run::Step::online)
            tour_answer_.online = model.online_on;
        if (const auto after = first_run::step_after(model.step, model.walk)) {
            step_to(*after);
        } else {
            tour_answer_.finished = true;
            show_menu();
        }
        return true;
    default:
        if (outcome.redraw || outcome.ask != first_run::Ask::none)
            lay_out_tour();
        return true;
    }
}

} // namespace oa::ui::settings
