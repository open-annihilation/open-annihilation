// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What photo mode's panel (oa/app/photo/photo_screen.hpp) reads from the
// match and asks of it, and the question photo mode asks over itself.
#include "oa/app/runtime.hpp"

#include "engine_settings_state.hpp"
#include "oa_layer.hpp"
#include "photo_state.hpp"

#include "oa/app/photo/photo_screen.hpp"
#include "oa/app/photo/photo_writer.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/console/game_fields.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace kit = oa::ui::kit;
namespace photo = oa::present::photo;

} // namespace

/// The match behind the photo panel.
struct Runtime::PhotoPanelHost final : PhotoHost {
    explicit PhotoPanelHost(Runtime& runtime) : runtime_(runtime) {}

    [[nodiscard]] PhotoVisit* photo_visit() override { return runtime_.photo_.get(); }

    [[nodiscard]] PhotoPanelFacts photo_facts() override {
        PhotoPanelFacts facts;
        const bool replay = runtime_.photo_time_is_replay();
        if (replay) {
            facts.clock = PhotoClock::replay;
            runtime_.note_replay_photo_pace();
            if (runtime_.photo_ != nullptr) {
                facts.replay_tick = runtime_.photo_->replay_tick_seen;
                facts.replay_length = runtime_.photo_->replay_length_seen;
            }
        } else if (!runtime_.photo_time_is_local())
            facts.clock = PhotoClock::shared;
        facts.now_ns = runtime_.frame_time_ns_;
        facts.frozen = runtime_.photo_frozen();
        facts.slow_speed = runtime_.photo_slow_speed();
        facts.picture_held = runtime_.photo_camera_locked();
        facts.shutter_eighth = runtime_.photo_shutter_eighth();
        if (runtime_.match_ != nullptr)
            facts.tick = runtime_.match_->state().game.tick;
        facts.alert = runtime_.photo_latest_under_attack();
        facts.chat_lines = runtime_.photo_chat_lines_since_enter();
        facts.zoom_limits = runtime_.photo_zoom_limits();
        facts.zoom_aim =
            runtime_.match_zoom_target_ > 0.F ? runtime_.match_zoom_target_ : runtime_.match_zoom_;
        facts.zoom_reason = runtime_.photo_zoom_reason();
        facts.angles = runtime_.live_camera_angles();
        facts.turn_reason = runtime_.photo_turn_reason();
        facts.turned = runtime_.live_renderer_active();
        facts.keeps_depth = runtime_.photo_card_keeps_depth();
        facts.look_shown = runtime_.photo_look_active();
        facts.on_card = runtime_.full_presentation();
        facts.map = runtime_.selected_map_name_runtime_;
        facts.folder = runtime_.photo_shots_folder();
        facts.writer = runtime_.photo_writer_.get();
        facts.copies = runtime_.photo_copy();
        facts.names_players = runtime_.photo_player_names();
        facts.touch = runtime_.touch_controls_active();
        facts.pixels_per_point = runtime_.touch_px_per_point();
        facts.pad_used = runtime_.pad_used();
        facts.fonts = runtime_.oa_layer().screen_fonts();
        return facts;
    }

    [[nodiscard]] PhotoChoices photo_choices() override {
        const photo::Machine machine = runtime_.photo_capture_machine();
        runtime_.snap_photo_factors(machine);
        return {runtime_.photo_size_plan(machine), runtime_.photo_poster_plan(machine)};
    }

    [[nodiscard]] std::optional<std::array<int32_t, 4>> photo_mark_window() override {
        return runtime_.poster_mark_window();
    }

    [[nodiscard]] std::string photo_chord(std::string_view action) override {
        return runtime_.bound_chord_text(action);
    }

    void photo_leave() override { runtime_.leave_photo_mode(); }

    void photo_zoom_to(float zoom) override {
        EngineSettingsState::ease_zoom_about_centre(runtime_, zoom);
    }

    void photo_classic_view() override {
        std::ignore = runtime_.answer_live_view_key("camera.classic-view");
    }

    void photo_follow_unit() override { runtime_.cycle_match_tracking(false); }

    void photo_turn_by(float degrees) override { std::ignore = runtime_.photo_turn(degrees); }

    void photo_tilt_by(float degrees) override { std::ignore = runtime_.photo_tilt(degrees); }

    void photo_set_running() override { std::ignore = runtime_.photo_run(); }

    void photo_set_slow(int32_t speed) override { std::ignore = runtime_.photo_slow(speed); }

    void photo_set_frozen() override { std::ignore = runtime_.photo_freeze(); }

    void photo_toggle_held_picture() override { std::ignore = runtime_.photo_hold_picture(); }

    void photo_step_tick() override { std::ignore = runtime_.photo_step(); }

    void photo_set_between(int32_t eighths) override {
        std::ignore = runtime_.photo_between(eighths);
    }

    void photo_set_copy(bool copies) override { runtime_.set_photo_copy(copies); }

    void photo_set_names(bool names) override { runtime_.set_photo_player_names(names); }

    void photo_take() override { runtime_.take_photo(); }

    void photo_copy_last() override { runtime_.copy_last_photo(); }

    void photo_set_size(int factor) override { runtime_.set_photo_size_factor(factor); }

    void photo_set_smooth(int factor) override { runtime_.set_photo_smooth_factor(factor); }

    void photo_choose_poster(bool on) override { runtime_.set_photo_poster(on); }

    void photo_choose_poster_extent(int extent) override {
        runtime_.set_photo_poster_extent(extent);
    }

    Runtime& runtime_;
};

void Runtime::open_photo_panel() {
    oa_layer().push(make_photo_screen(std::make_unique<PhotoPanelHost>(*this)));
}

void Runtime::ask_photo_close(std::string asked) {
    if (!photo_mode() || photo_asks())
        return;
    kit::Question question = photo_close_question(std::move(asked));
    QuestionScreen::Host answers;
    answers.answer = [this](int32_t button) {
        // The run ends once the input that answered is done, leaving the
        // match first (finish_quit_request), as Yes on the match's question.
        if (button == 0) {
            quit_requested_ = true;
            quit_reason_.clear();
        }
        return true;
    };
    // It goes with photo mode.
    answers.tick = [this] { return !photo_mode(); };
    OaLayer& layer = oa_layer();
    auto screen =
        std::make_unique<QuestionScreen>(layer, Screen::match, std::move(question), answers);
    screen->show_over_match();
    layer.push(std::move(screen));
}

bool Runtime::photo_asks() const {
    return photo_mode() && oa_layer_ != nullptr && oa_layer_->find(kPhotoCloseQuestion) != nullptr;
}

void Runtime::toggle_photo_panel() {
    if (photo_ == nullptr)
        return;
    photo_->panel_shown = !photo_->panel_shown;
}

bool Runtime::photo_panel_shown() const noexcept {
    return photo_ != nullptr && photo_->panel_shown;
}

bool Runtime::photo_focus_ring_shown() const {
    if (oa_layer_ == nullptr || !photo_mode())
        return false;
    const LayerScreen* screen = oa_layer_->find(kPhotoScreen);
    if (screen == nullptr)
        return false;
    return kit::focus_ring_visible(screen->interaction());
}

bool Runtime::offer_photo_pointer(ScreenInputKind kind, float x, float y) {
    if (!photo_mode() || oa_layer_ == nullptr)
        return false;
    // The press is a finger's, so the layer hands the panel the finger's reach.
    bool& finger = engine_settings_state().finger_pointer;
    const bool was_finger = finger;
    finger = true;
    ScreenInput input{};
    input.kind = kind;
    input.button = 1;
    input.clicks = kind == ScreenInputKind::pointer_down ? uint8_t{1} : uint8_t{0};
    input.x = x;
    input.y = y;
    const bool taken = oa_layer().take_input(input);
    finger = was_finger;
    return taken;
}

void Runtime::cycle_photo_guides() {
    if (photo_ == nullptr)
        return;
    cycle_photo_guide(*photo_);
}

void Runtime::remember_photo_thumbnail(
    const std::vector<uint8_t>& rgb, uint32_t width, uint32_t height
) {
    if (photo_ == nullptr)
        return;
    keep_photo_thumbnail(*photo_, rgb, width, height);
}

void Runtime::show_photo_toast(std::string name, bool copied) {
    if (photo_ == nullptr)
        return;
    show_photo_notice(*photo_, std::move(name), copied);
}

void Runtime::clear_photo_thumbnail() noexcept {
    if (photo_ == nullptr)
        return;
    drop_photo_thumbnail(*photo_);
}

} // namespace oa::app
