// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Photo mode over a battle: opening and closing it, its clock, what the keys,
// the pointer, a gamepad and fingers do in it, and the frame it is drawn in.

#include "runtime_photo.hpp"

#include "match_setup.hpp"
#include "runtime_photo_parts.hpp"

#include "oa/app/photo/photo_clipboard.hpp"
#include "oa/app/photo/photo_saving.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/middle_pan.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/touch.hpp"
#include "oa/present/photo/looks.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/oa_layer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>
#include <utility>

namespace oa::kingdoms::app {

namespace {

namespace actions = oa::ui::pad_controls;
namespace photo = oa::present::photo;
using oa::app::PhotoClock;
using oa::app::PhotoVisit;
using oa::data::languages::interface_text;
using oa::ui::key_bindings::Phase;

/// Ticks a second of a battle at its normal speed.
constexpr uint64_t normal_ticks = 30;
/// Ticks a second for each step of the slow speeds, 1 to 9.
constexpr uint64_t slow_ticks = 3;
constexpr int32_t slowest = 1;
constexpr int32_t fastest_slow = 9;
/// The most ticks one frame catches up on.
constexpr uint64_t most_ticks_a_frame = 4;
/// Degrees one press of a turn or tilt key moves the view.
constexpr float turn_step = 5.0F;

std::string shown_text(std::string_view english) {
    return std::string(interface_text(english));
}

} // namespace

/// The panel's hold on a visit: what it reads, and what its controls do.
class PhotoMode::Parts::Host final : public oa::app::PhotoHost {
  public:

    explicit Host(Parts& parts) : parts_(parts) {}

    [[nodiscard]] PhotoVisit* photo_visit() override {
        return parts_.open() ? &*parts_.visit : nullptr;
    }

    [[nodiscard]] oa::app::PhotoPanelFacts photo_facts() override {
        const auto now = parts_.facts();
        const auto& photo = *parts_.visit;
        auto& game = parts_.runtime;
        oa::app::PhotoPanelFacts facts;
        facts.now_ns = parts_.now_ns;
        facts.clock = now.shared     ? PhotoClock::shared
                      : now.recorded ? PhotoClock::replay
                                     : PhotoClock::own;
        facts.frozen = parts_.frozen();
        facts.slow_speed = photo.time == PhotoVisit::Time::slow ? photo.slow_speed : 0;
        facts.halves_replay = false;
        facts.picture_held = photo.picture_held;
        facts.tick = now.tick;
        facts.replay_tick = now.tick;
        facts.replay_length = now.last_tick;
        facts.chat_lines = now.chat_lines;
        facts.zoom_limits = now.zoom_range;
        facts.zoom_aim = now.zoom_aim;
        facts.angles = now.angles;
        facts.turn_reason = parts_.turn_reason();
        facts.turned = now.turned;
        facts.look_shown = photo_look_changes(photo, !now.turned);
        facts.on_card = now.on_card;
        facts.offers_between = !now.shared;
        facts.offers_depth_of_field = true;
        facts.keeps_depth = now.keeps_depth;
        facts.shutter_eighth = photo.shutter ? std::clamp(photo.shutter_eighth, 0, 8) : 8;
        facts.map = now.map;
        facts.folder = parts_.folder();
        facts.writer = parts_.writer.get();
        facts.copies = parts_.copies();
        facts.names_players = parts_.names_players();
        facts.touch = game.touch_finger;
        if (game.touch_finger && game.touch.scale_milli > 0) {
            constexpr float thousandths = 1000.0F;
            facts.pixels_per_point = static_cast<float>(game.touch.scale_milli) / thousandths;
        }
        facts.pad_used = game.touch_pad;
        facts.fonts = game.oa_screens->layer().screen_fonts();
        return facts;
    }

    [[nodiscard]] oa::app::PhotoChoices photo_choices() override { return parts_.choices(); }

    [[nodiscard]] std::optional<std::array<int32_t, 4>> photo_mark_window() override {
        const auto& photo = *parts_.visit;
        if (photo.poster_mark_w <= 1 || photo.poster_mark_h <= 1 || parts_.facts().turned)
            return std::nullopt;
        return parts_.runtime.oa_screens->on_layer(parts_.camera().place_of(
            photo.poster_mark_x, photo.poster_mark_z, photo.poster_mark_w, photo.poster_mark_h
        ));
    }

    [[nodiscard]] std::string photo_chord(std::string_view action) override {
        return parts_.runtime.oa_screens->key_text(action);
    }

    void photo_leave() override {
        // The panel is closed while a jump starts the battle again. The visit stays.
        if (parts_.guard_camera)
            return;
        parts_.leave();
    }

    void photo_zoom_to(float zoom) override {
        if (!parts_.visit->picture_held)
            parts_.camera().ease_to(zoom);
    }

    void photo_classic_view() override {
        if (!parts_.visit->picture_held)
            parts_.camera().straighten();
    }

    void photo_follow_unit() override {
        if (!parts_.visit->picture_held)
            (void)follow_photo_unit(*parts_.runtime.battle, false);
    }

    void photo_turn_by(float degrees) override { parts_.turn(degrees, 0.0F); }

    void photo_tilt_by(float degrees) override { parts_.turn(0.0F, degrees); }

    void photo_set_running() override { parts_.run(); }

    void photo_set_slow(int32_t speed) override { parts_.slow(speed); }

    void photo_set_frozen() override { parts_.freeze(); }

    void photo_toggle_held_picture() override { parts_.toggle_held_picture(); }

    void photo_step_tick() override { parts_.step(); }

    void photo_set_between(int32_t eighths) override {
        if (parts_.facts().shared || !parts_.frozen())
            return;
        if (eighths < 0 || eighths > 8)
            return;
        parts_.visit->shutter = true;
        parts_.visit->shutter_eighth = eighths;
    }

    void photo_set_copy(bool copies) override {
        parts_.runtime.oa_screens->keep_preference(
            oa::app::kPhotoCopyPreference, copies ? "1" : "0"
        );
    }

    void photo_set_names(bool names) override {
        parts_.runtime.oa_screens->keep_preference(
            oa::app::kPhotoNamesPreference, names ? "1" : "0"
        );
    }

    void photo_take() override { parts_.take_photo(); }

    void photo_copy_last() override { parts_.copy_last(); }

    void photo_set_size(int factor) override {
        const auto now = parts_.facts();
        if (choose_photo_size(*parts_.visit, parts_.sizes(now, parts_.machine(now)), factor))
            (void)parts_.choices();
    }

    void photo_set_smooth(int factor) override {
        const auto now = parts_.facts();
        if (choose_photo_smooth(*parts_.visit, parts_.sizes(now, parts_.machine(now)), factor))
            (void)parts_.choices();
    }

    void photo_choose_poster(bool on) override {
        const auto now = parts_.facts();
        if (on)
            oa::app::choose_photo_poster(*parts_.visit, parts_.posters(now, parts_.machine(now)));
        else
            oa::app::drop_photo_poster(*parts_.visit);
    }

    void photo_choose_poster_extent(int extent) override {
        const auto now = parts_.facts();
        oa::app::choose_photo_poster_extent(
            *parts_.visit, parts_.posters(now, parts_.machine(now)), extent
        );
    }

  private:

    Parts& parts_;
};

// ---------------------------------------------------------------------------------------------
// The visit

bool PhotoMode::Parts::open() const {
    return visit && runtime.showing_battle && runtime.battle && runtime.battle == battle.lock() &&
           battle_photo(*runtime.battle) != nullptr;
}

bool PhotoMode::Parts::can_open() const {
    return !visit && runtime.showing_battle && runtime.battle && runtime.frame &&
           !runtime.chooser && !runtime.options_dialog && !runtime.requester && !runtime.match &&
           !runtime.oa_screens->modal() && battle_photo_opens(*runtime.battle);
}

bool PhotoMode::Parts::enter() {
    if (!can_open())
        return false;
    runtime_calls::ready_battle_input(runtime);
    oa::kingdoms::ui::touch::drop_fingers(runtime.touch);
    if (runtime.touch_modifiers_held) {
        set_battle_modifiers(*runtime.battle, false, false, false);
        runtime.touch_modifiers_held = false;
    }
    auto& screens = *runtime.oa_screens;
    keys_overlay = screens.overlay_shown();
    if (keys_overlay)
        screens.toggle_keys_overlay();
    battle = runtime.battle;
    open_battle_photo(*runtime.battle, false);
    viewer_was_paused = runtime.battle->viewer && runtime.battle->viewer->paused;
    const auto now = facts();
    visit.emplace();
    // A battle of this machine stands still. A recording goes on as it was,
    // and nothing holds a battle others play too.
    if (!now.shared && (!now.recorded || now.paused))
        visit->time = PhotoVisit::Time::frozen;
    scene().held = visit->time == PhotoVisit::Time::frozen;
    steps = 0;
    arrows = {};
    fingers.clear();
    previewed.clear();
    screens.layer().push(oa::app::make_photo_screen(std::make_unique<Host>(*this)));
    runtime.pending.emplace_back("Photo mode opened");
    return true;
}

void PhotoMode::Parts::leave() {
    if (!visit)
        return;
    guard_camera = false;
    const bool there = open();
    // A step back holds the landing. The bar's own pause is what remains.
    if (there && runtime.battle->viewer)
        runtime.battle->viewer->paused = viewer_was_paused;
    const bool waiting = visit->capture_waiting;
    // The file is written off this frame. Finish it before the mode ends, so
    // the player is told it saved even when the next frame never comes.
    if (writer) {
        writer->wait_until_idle();
        publish();
    }
    visit.reset();
    auto& screens = *runtime.oa_screens;
    if (auto* panel = screens.layer().find(oa::app::kPhotoScreen))
        screens.layer().close(panel);
    preview = {};
    fingers.clear();
    if (there) {
        close_battle_photo(*runtime.battle);
        // A photo asked for before the first picture is dropped, and said so.
        if (waiting)
            tell_battle_player(*runtime.battle, shown_text("Photo not taken"));
        if (keys_overlay && !screens.overlay_shown() && battle_photo_stays(*runtime.battle))
            screens.toggle_keys_overlay();
    }
    keys_overlay = false;
    battle.reset();
    noted.clear();
    runtime.pending.emplace_back("Photo mode closed");
}

// ---------------------------------------------------------------------------------------------
// The clock

bool PhotoMode::Parts::frozen() const {
    return visit->time == PhotoVisit::Time::frozen;
}

void PhotoMode::Parts::run() {
    const auto now = facts();
    if (now.shared) {
        if (visit->picture_held)
            toggle_held_picture();
        return;
    }
    visit->time = PhotoVisit::Time::running;
    visit->slow_speed = 0;
    // A battle its own pause holds is played tick by tick, and stays paused.
    visit->slow_interval_ns =
        now.paused ? oa::app::frame_pacing::kNanosecondsPerSecond / normal_ticks : 0;
    visit->slow_origin_ns = now_ns;
    visit->slow_granted = 0;
    clear_shutter();
}

void PhotoMode::Parts::clear_shutter() {
    visit->shutter = false;
    visit->shutter_eighth = 0;
}

void PhotoMode::Parts::freeze() {
    if (facts().shared)
        return;
    const bool entering = visit->time != PhotoVisit::Time::frozen;
    visit->time = PhotoVisit::Time::frozen;
    visit->slow_speed = 0;
    visit->slow_interval_ns = 0;
    if (entering)
        clear_shutter();
}

void PhotoMode::Parts::slow(int32_t speed) {
    const int32_t paced = std::clamp(speed, slowest, fastest_slow);
    if (facts().shared || (visit->time == PhotoVisit::Time::slow && visit->slow_speed == paced))
        return;
    visit->time = PhotoVisit::Time::slow;
    visit->slow_speed = paced;
    visit->slow_interval_ns =
        oa::app::frame_pacing::kNanosecondsPerSecond / (static_cast<uint64_t>(paced) * slow_ticks);
    visit->slow_origin_ns = now_ns;
    visit->slow_granted = 0;
    clear_shutter();
}

void PhotoMode::Parts::step() {
    if (facts().shared)
        return;
    clear_shutter();
    freeze();
    ++steps;
}

void PhotoMode::Parts::set_shutter(int32_t by) {
    const auto now = facts();
    if (now.shared) {
        tell(shown_text("Shared game"), {}, false);
        return;
    }
    if (!frozen()) {
        tell(shown_text("Freeze the picture"), {}, false);
        return;
    }
    const int32_t at = visit->shutter ? std::clamp(visit->shutter_eighth, 0, 8) : 8;
    visit->shutter = true;
    visit->shutter_eighth = std::clamp(at + by, 0, 8);
}

void PhotoMode::Parts::jump_recording(int32_t delta) {
    const auto now = facts();
    if (now.shared) {
        tell(shown_text("Shared game"), {}, false);
        return;
    }
    if (!now.recorded) {
        tell(shown_text("Only while a recording plays"), {}, false);
        return;
    }
    const int64_t last = now.last_tick;
    const int64_t tick = now.tick;
    int64_t target = tick + static_cast<int64_t>(delta);
    if (target < 0)
        target = 0;
    if (target > last)
        target = last;
    if (target == tick) {
        tell(shown_text(delta < 0 ? "Already at the start" : "Already at the end"), {}, false);
        return;
    }
    if (runtime.battle->viewer)
        runtime.battle->viewer->paused = true;
    clear_shutter();
    freeze();
    guard_stand = camera().stand();
    guard_camera = true;
    guard_after = 1;
    runtime.battle->photo_seek = static_cast<uint32_t>(target);
}

void PhotoMode::Parts::freeze_or_run() {
    if (facts().shared)
        toggle_held_picture();
    else if (frozen())
        run();
    else
        freeze();
}

void PhotoMode::Parts::change_speed(int32_t by) {
    // Frozen, the nine slow speeds, and the battle's own.
    int32_t at = 0;
    if (visit->time == PhotoVisit::Time::slow)
        at = visit->slow_speed;
    else if (visit->time == PhotoVisit::Time::running)
        at = fastest_slow + 1;
    at += by;
    if (at <= 0)
        freeze();
    else if (at > fastest_slow)
        run();
    else
        slow(at);
}

void PhotoMode::Parts::toggle_held_picture() {
    const auto now = facts();
    if (!now.shared)
        return;
    if (visit->picture_held) {
        visit->picture_held = false;
        visit->held_rgb.clear();
        scene().covered = false;
        camera().take_stand(held_stand);
        return;
    }
    if (!read_battle_photo(*runtime.battle, visit->held_rgb))
        return;
    visit->held_width = static_cast<uint32_t>(now.width);
    visit->held_height = static_cast<uint32_t>(now.height);
    visit->held_tick = now.tick;
    visit->picture_held = true;
    visit->dragging = false;
    held = now;
    held_stand = camera().stand();
    scene().covered = true;
}

// ---------------------------------------------------------------------------------------------
// Input

std::string PhotoMode::Parts::turn_reason() const {
    const auto now = facts();
    if (!now.on_card)
        return shown_text("Needs Full acceleration");
    if (!runtime.oa_screens->settings().allow_full_3d)
        return shown_text("Needs Allow full 3D mode");
    return now.turns ? std::string{} : shown_text("Not available here");
}

void PhotoMode::Parts::turn(float yaw, float pitch) {
    if (visit->picture_held)
        return;
    if (auto reason = turn_reason(); !reason.empty()) {
        tell(reason, reason, false);
        return;
    }
    (void)camera().turn_by(yaw, pitch);
}

void PhotoMode::Parts::mark_view() {
    if (visit->picture_held)
        return;
    const auto now = facts();
    oa::app::mark_photo_view(*visit, view_of(now));
    oa::app::choose_photo_poster_extent(
        *visit, posters(now, machine(now)), static_cast<int>(photo::PosterExtent::marked)
    );
}

bool PhotoMode::Parts::take_action(std::string_view action) {
    const bool moves = !visit->picture_held;
    const auto grow = [&](int across, int down) {
        if (moves)
            oa::app::grow_photo_mark(*visit, view_of(facts()), across, down);
    };
    if (action == "game.photo-mode" || action == "photo.leave" || action == "game.back")
        leave();
    else if (action == "photo.capture")
        take_photo();
    else if (action == "photo.copy")
        copy_last();
    else if (action == "photo.freeze" || action == "game.pause")
        freeze_or_run();
    else if (action == "photo.step")
        step();
    else if (action == "photo.shutter-back")
        set_shutter(-1);
    else if (action == "photo.shutter-on")
        set_shutter(1);
    else if (action == "photo.step-back")
        jump_recording(-1);
    else if (action == "photo.scrub-back")
        jump_recording(-300);
    else if (action == "photo.scrub-forward")
        jump_recording(300);
    else if (action == "photo.scrub-back-long")
        jump_recording(-1800);
    else if (action == "photo.scrub-forward-long")
        jump_recording(1800);
    else if (action == "photo.zoom-in" || action == "photo.zoom-out") {
        if (moves)
            camera().zoom_by(action == "photo.zoom-in" ? 1.0F : -1.0F);
    } else if (action == "photo.turn-left")
        turn(-turn_step, 0.0F);
    else if (action == "photo.turn-right")
        turn(turn_step, 0.0F);
    else if (action == "photo.tilt-up")
        turn(0.0F, turn_step);
    else if (action == "photo.tilt-down")
        turn(0.0F, -turn_step);
    else if (action == "photo.panel")
        visit->panel_shown = !visit->panel_shown;
    else if (action == "photo.guides")
        oa::app::cycle_photo_guide(*visit);
    else if (action == "photo.mark")
        mark_view();
    else if (action == "photo.mark-left")
        grow(-1, 0);
    else if (action == "photo.mark-right")
        grow(1, 0);
    else if (action == "photo.mark-up")
        grow(0, -1);
    else if (action == "photo.mark-down")
        grow(0, 1);
    else if (action == "camera.follow" || action == "camera.follow-previous") {
        if (moves)
            (void)follow_photo_unit(*runtime.battle, action == "camera.follow-previous");
    } else if (action == "camera.centre") {
        if (moves)
            centre_battle_photo(*runtime.battle);
    } else if (action == "game.speed-up")
        change_speed(1);
    else if (action == "game.speed-down")
        change_speed(-1);
    else
        return false;
    return true;
}

bool PhotoMode::Parts::take_pad(const MenuEvent& event) {
    if (event.released)
        return true;
    const auto action = oa::kingdoms::ui::touch::photo_pad_action(runtime.touch, event.key);
    if (runtime.oa_screens->press_photo_panel(event, action))
        return true;
    if (action == actions::Action::photo_capture)
        take_photo();
    else if (action == actions::Action::photo_leave)
        leave();
    else if (action == actions::Action::photo_freeze)
        freeze_or_run();
    else if (action == actions::Action::photo_panel)
        visit->panel_shown = !visit->panel_shown;
    else if (action == actions::Action::photo_mark)
        mark_view();
    return true;
}

void PhotoMode::Parts::take_pointer(const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    const auto x = static_cast<float>(event.x);
    const auto y = static_cast<float>(event.y);
    const bool main = !event.middle && (event.finger || camera().pressed_for(event, "photo.pan"));
    if (event.kind == Kind::press && main) {
        if (oa::app::photo_marks_area(*visit)) {
            oa::app::begin_photo_mark(*visit, x, y, camera().map_at(x, y));
        } else {
            visit->dragging = true;
            visit->drag_moved = false;
            visit->drag_x = x;
            visit->drag_y = y;
        }
    } else if (event.kind == Kind::release && !event.middle) {
        oa::app::end_photo_mark(*visit);
        visit->dragging = visit->drag_moved = false;
    } else if (event.kind == Kind::move && visit->poster_marking) {
        if (oa::app::photo_mark_moves(*visit, x, y))
            oa::app::move_photo_mark(*visit, view_of(facts()), camera().map_at(x, y));
    } else if (event.kind == Kind::move && visit->dragging) {
        const float across = x - visit->drag_x;
        const float down = y - visit->drag_y;
        constexpr float slop = oa::app::middle_pan::kClickSlop;
        if (across * across + down * down > slop * slop)
            visit->drag_moved = true;
        if (visit->drag_moved) {
            scene().followed = 0;
            camera().drag_picture(across, down);
            visit->drag_x = x;
            visit->drag_y = y;
        }
    }
    // The middle button's pan, and the drag that turns the view.
    if (!event.finger && camera().take(event))
        scene().followed = 0;
}

void PhotoMode::Parts::take_fingers(const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    const Finger now{event.finger_id, static_cast<float>(event.x), static_cast<float>(event.y)};
    const auto known = std::ranges::find(fingers, now.id, &Finger::id);
    if (event.kind == Kind::press && known == fingers.end()) {
        fingers.push_back(now);
        // The second finger ends what the first one dragged.
        if (fingers.size() == 2) {
            oa::app::end_photo_mark(*visit);
            visit->dragging = false;
        }
    }
    if (event.kind == Kind::move && known != fingers.end() && fingers.size() == 2) {
        const Finger other = fingers[known == fingers.begin() ? 1 : 0];
        const float was_x = known->x - other.x;
        const float was_y = known->y - other.y;
        const float x = now.x - other.x;
        const float y = now.y - other.y;
        const float before = std::hypot(was_x, was_y);
        const float after = std::hypot(x, y);
        if (before > 1.0F && after > 1.0F) {
            camera().drag_picture((now.x - known->x) / 2, (now.y - known->y) / 2);
            camera().pinch_picture(after / before, (now.x + other.x) / 2, (now.y + other.y) / 2);
            const float twist = std::atan2(was_x * y - was_y * x, was_x * x + was_y * y);
            if (facts().turns)
                (void)camera().turn_by(twist * 180.0F / std::numbers::pi_v<float>, 0.0F);
        }
    } else if (fingers.size() < 2) {
        take_pointer(event);
    }
    if (event.kind == Kind::release)
        std::erase_if(fingers, [&](const Finger& one) { return one.id == now.id; });
    else if (
        const auto held_down = std::ranges::find(fingers, now.id, &Finger::id);
        held_down != fingers.end()
    )
        *held_down = now;
}

std::optional<bool> PhotoMode::Parts::take(const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    const auto fired = runtime.oa_screens->fired();
    const auto asked = [&](std::string_view action) {
        return event.kind == Kind::key && std::ranges::any_of(fired, [&](const auto& one) {
                   return one.phase == Phase::pressed && one.action == action;
               });
    };
    if (!open()) {
        if (!asked("game.photo-mode") || !enter())
            return std::nullopt;
        return true;
    }
    constexpr auto start = static_cast<int32_t>(oa::app::automation::PadButton::start);
    const bool menu =
        event.kind == Kind::battle_menu || asked("game.menu") || asked("ui.settings") ||
        (event.kind == Kind::key &&
         (event.key == menu_keys::f1 || event.key == menu_keys::f2 || event.settings_shortcut)) ||
        (event.kind == Kind::pad && !event.released && event.key == start);
    if (menu) {
        leave();
        return std::nullopt;
    }
    if (event.kind == Kind::accept_exit || event.kind == Kind::decline_exit)
        return std::nullopt;
    if (event.kind == Kind::pad) {
        runtime.touch_pad = true;
        return take_pad(event);
    }
    if (event.kind == Kind::move || event.kind == Kind::press || event.kind == Kind::release) {
        runtime.battle_x = event.x;
        runtime.battle_y = event.y;
        runtime.touch_finger = runtime.touch_finger || event.finger;
        if (visit->picture_held)
            return true;
        if (event.finger)
            take_fingers(event);
        else
            take_pointer(event);
        return true;
    }
    if (event.kind == Kind::wheel) {
        if (!visit->picture_held)
            (void)camera().take(event);
        return true;
    }
    if (event.kind != Kind::key && event.kind != Kind::key_up)
        return true;
    constexpr std::array<int32_t, 4> arrow_keys{
        menu_keys::left, menu_keys::right, menu_keys::up, menu_keys::down
    };
    const auto arrow = std::ranges::find(arrow_keys, event.key);
    const auto at = static_cast<std::size_t>(arrow - arrow_keys.begin());
    if (event.kind == Kind::key_up) {
        if (arrow != arrow_keys.end())
            arrows[at] = false;
        return true;
    }
    // A photo action comes before one of the battle's on the same key.
    for (const bool own : {true, false})
        for (const auto& one : fired) {
            const std::string action(one.action);
            const bool answers = one.phase == Phase::pressed || one.phase == Phase::repeated;
            if (answers && action.starts_with("photo.") == own && take_action(action))
                return true;
        }
    if (event.key == menu_keys::escape) {
        if (!event.repeat)
            leave();
        return true;
    }
    if (arrow != arrow_keys.end())
        arrows[at] = !event.system;
    else if (!visit->picture_held && camera().take(event))
        scene().followed = 0;
    return true;
}

// ---------------------------------------------------------------------------------------------
// The frame

void PhotoMode::Parts::begin_frame() {
    now_ns = runtime.headless ? now_ns + oa::app::frame_pacing::kNanosecondsPerSecond / normal_ticks
                              : oa::app::frame_pacing::steady_now_ns();
    // A jump back starts the battle again before its camera exists. The visit
    // stays, and binds once the camera is there.
    if (visit && guard_camera && !open())
        rebind();
    if (!open())
        return;
    if (!battle_photo_stays(*runtime.battle)) {
        leave();
        return;
    }
    auto& frame = scene();
    const auto now = facts();
    frame.selection = visit->show_selection;
    frame.health_bars = visit->show_health_bars;
    frame.now_ns = now_ns;
    const bool paced = visit->slow_interval_ns != 0;
    frame.held = !now.shared && (visit->time != PhotoVisit::Time::running || paced);
    if (frame.held) {
        uint64_t due = std::exchange(steps, 0U);
        if (paced) {
            const uint64_t reached = (now_ns - visit->slow_origin_ns) / visit->slow_interval_ns;
            due += std::min(reached - visit->slow_granted, most_ticks_a_frame);
            visit->slow_granted = reached;
        }
        frame.ticks = static_cast<uint32_t>(due);
    }
    const auto way = [this](std::size_t back, std::size_t on) {
        return static_cast<int32_t>(arrows[on]) - static_cast<int32_t>(arrows[back]);
    };
    const bool still = visit->picture_held;
    frame.pan_x = still ? 0 : way(0, 1);
    frame.pan_z = still ? 0 : way(2, 3);
    const bool hold_shutter = visit->shutter && frozen() && !now.shared;
    frame.shutter = hold_shutter;
    const int32_t eighth = visit->shutter ? std::clamp(visit->shutter_eighth, 0, 8) : 8;
    frame.between = hold_shutter ? static_cast<uint32_t>(eighth) * (0x10000u / 8u) : 0x10000u;
    frame.blur =
        oa::present::photo::photo_tilt_radius(std::clamp(visit->look_depth_of_field, 0, 32), 1);
    frame.haze = std::clamp(visit->look_haze, 0, 100);
    frame.guard_camera = guard_camera;
    frame.guard = guard_stand;
}

void PhotoMode::Parts::end_frame() {
    publish();
    if (!open())
        return;
    visit->drawn_since_enter = scene().pictures != 0;
    if (visit->capture_waiting && visit->drawn_since_enter)
        take_photo();
    show_preview();
    note_visit();
    // The step back is asked for on this frame and carried out on the next.
    // The guard stays until that seek has gone and the run to it has finished.
    if (guard_camera && runtime.battle && !runtime.battle->photo_seek &&
        !runtime.battle->run_ahead_to) {
        if (guard_after > 0)
            --guard_after;
        if (guard_after <= 0)
            guard_camera = false;
    }
}

void PhotoMode::Parts::note_visit() {
    if (!runtime.headless || !open())
        return;
    const auto now = facts();
    const auto& shot = *visit;
    const char* time = "running";
    if (shot.time == PhotoVisit::Time::frozen)
        time = "frozen";
    else if (shot.time == PhotoVisit::Time::slow)
        time = "slow";
    const int zoom = static_cast<int>(std::lround(static_cast<double>(now.zoom) * 1000.0));
    std::ostringstream line;
    line << "Photo visit: time " << time << " speed " << shot.slow_speed << " tick " << now.tick
         << " zoom " << zoom << " x " << now.view_x << " z " << now.view_z << " guide "
         << static_cast<int>(shot.guide) << " panel " << (shot.panel_shown ? 1 : 0) << " mark "
         << shot.poster_mark_w << 'x' << shot.poster_mark_h << " preset "
         << static_cast<int>(shot.look_preset) << " vignette " << shot.look_vignette
         << " roundness " << shot.look_roundness << " grain " << shot.look_grain << " grainsize "
         << shot.look_grain_size << " frame " << static_cast<int>(shot.look_frame) << " selection "
         << (shot.show_selection ? 1 : 0) << " bars " << (shot.show_health_bars ? 1 : 0) << " size "
         << shot.size_factor << " smooth " << shot.smooth_factor << " poster "
         << (shot.poster ? 1 : 0) << " extent " << static_cast<int>(shot.poster_extent) << " names "
         << (names_players() ? 1 : 0) << " copy " << (copies() ? 1 : 0);
    uint32_t fraction = 0x10000;
    if (runtime.battle && runtime.battle->state && runtime.battle->state->software)
        fraction = runtime.battle->state->software->between;
    const int shutter = shot.shutter ? std::clamp(shot.shutter_eighth, 0, 8) : 8;
    line << " shutter " << shutter << " fraction " << fraction << " haze " << shot.look_haze
         << " band " << shot.look_tilt_centre << " bandw " << shot.look_tilt_width << " blur "
         << shot.look_tilt_radius << " dof " << shot.look_depth_of_field;
    const std::string text = line.str();
    if (text == noted)
        return;
    noted = text;
    runtime.pending.push_back(text);
}

namespace {

/// One axis of a stick past the dead zone, keeping its sign. 0 at rest.
float stick_axis(float value) {
    const float magnitude = oa::ui::pad_controls::stick_deflection({value, 0.0F});
    if (magnitude == 0.0F)
        return 0.0F;
    return value < 0.0F ? -magnitude : magnitude;
}

} // namespace

void PhotoMode::Parts::move_sticks(
    oa::ui::pad_controls::Vec2 left, oa::ui::pad_controls::Vec2 right, uint64_t now_ms
) {
    if (!open() || visit->picture_held)
        return;
    constexpr uint64_t longest_ms = 100;
    constexpr uint64_t frame_ms = 1000 / normal_ticks;
    const uint64_t previous = std::exchange(stick_ms, now_ms);
    uint64_t elapsed_ms = frame_ms;
    if (previous != 0 && now_ms > previous)
        elapsed_ms = std::min(now_ms - previous, longest_ms);
    const bool swapped = runtime.pad_settings.left_handed;
    const auto pan_stick = swapped ? right : left;
    const auto aim_stick = swapped ? left : right;
    const float pan = oa::ui::pad_controls::stick_deflection(pan_stick);
    const float seconds = static_cast<float>(elapsed_ms) / 1000.0F;
    if (pan > 0.0F) {
        scene().followed = 0;
        if (oa::app::photo_marks_area(*visit)) {
            const int across = pan_stick.x > 0.0F ? 1 : pan_stick.x < 0.0F ? -1 : 0;
            const int down = pan_stick.y > 0.0F ? 1 : pan_stick.y < 0.0F ? -1 : 0;
            oa::app::grow_photo_mark(*visit, view_of(facts()), across, down);
        } else if (runtime.battle->state) {
            const auto speed = runtime.battle->state->options.scroll_speed;
            const double distance = oa::app::frame_pacing::scroll_distance(
                static_cast<uint8_t>(std::clamp<int32_t>(speed, 0, 255)), elapsed_ms * 1000000ULL
            );
            const float length = std::hypot(pan_stick.x, pan_stick.y);
            const float pace = pan * pan;
            if (length > 0.0F) {
                camera().drag_picture(
                    pan_stick.x / length * pace * static_cast<float>(distance),
                    pan_stick.y / length * pace * static_cast<float>(distance)
                );
            }
        }
    }
    const float y = stick_axis(aim_stick.y);
    if (y != 0.0F) {
        const float aim = facts().zoom_aim;
        camera().ease_to(aim * std::exp2(-y * seconds));
    }
    const float x = stick_axis(aim_stick.x);
    if (x == 0.0F) {
        stick_turn_told = false;
    } else if (const auto reason = turn_reason(); !reason.empty()) {
        if (!stick_turn_told) {
            tell(reason, reason, false);
            stick_turn_told = true;
        }
    } else {
        (void)camera().turn_by(x * 90.0F * seconds, 0.0F);
    }
}

void PhotoMode::Parts::rebind() {
    if (!visit || !runtime.showing_battle || !runtime.battle || !runtime.battle->state)
        return;
    // Hold the new clock at the landing even before its camera is ready.
    if (runtime.battle->viewer)
        runtime.battle->viewer->paused = true;
    auto& state = *runtime.battle->state;
    if (!state.camera || !state.software || state.software->frame.width() <= 0)
        return;
    battle = runtime.battle;
    if (!state.photo)
        open_battle_photo(*runtime.battle, visit->time == PhotoVisit::Time::frozen);
    if (!state.photo)
        return;
    if (guard_camera)
        camera().take_stand(guard_stand);
    scene().held = visit->time == PhotoVisit::Time::frozen;
    if (runtime.battle->viewer)
        runtime.battle->viewer->paused = true;
    auto& screens = *runtime.oa_screens;
    if (screens.layer().find(oa::app::kPhotoScreen) == nullptr)
        screens.layer().push(oa::app::make_photo_screen(std::make_unique<Host>(*this)));
}

// ---------------------------------------------------------------------------------------------
// The run's own calls

PhotoMode::PhotoMode(Runtime& runtime) : parts_(std::make_unique<Parts>(runtime)) {
}

PhotoMode::~PhotoMode() {
    if (parts_->writer)
        parts_->writer->finish();
}

bool PhotoMode::open() const {
    return parts_->open();
}

bool PhotoMode::enter() {
    return parts_->enter();
}

void PhotoMode::leave() {
    parts_->leave();
}

void PhotoMode::settle() {
    // A jump back has replaced the battle and is waiting for its camera.
    const bool jumping =
        parts_->guard_camera && parts_->runtime.showing_battle && parts_->runtime.battle;
    if (parts_->visit && !parts_->open() && !jumping)
        parts_->leave();
}

std::optional<bool> PhotoMode::take(const MenuEvent& event) {
    return parts_->take(event);
}

void PhotoMode::begin_frame() {
    parts_->begin_frame();
}

void PhotoMode::end_frame() {
    parts_->end_frame();
}

void PhotoMode::rebind() {
    parts_->rebind();
}

void PhotoMode::move_sticks(
    oa::ui::pad_controls::Vec2 left, oa::ui::pad_controls::Vec2 right, uint64_t now_ms
) {
    parts_->move_sticks(left, right, now_ms);
}

} // namespace oa::kingdoms::app
