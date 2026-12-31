// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// SDL event dispatch, menu audio and movie playback.
#include "oa/app/runtime.hpp"
#include "ta_camera_adapter.hpp"
#include "oa/app/menu_reading_order.hpp"
#include "engine_settings_menu_host.hpp"
#include "oa_layer.hpp"
#include "gui_actions.hpp"
#include "pad_state.hpp"
#include "photo_state.hpp"
#include "oa/app/hook_call.hpp"
#include "oa/app/shell/middle_pan.hpp"
#include "oa/app/mcp_quit.hpp"
#include "oa/data/campaign/campaign_file.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/media/intro_player.hpp"
#include "oa/ui/gui_input.hpp"
#include "oa/ui/gui_input/gadget_panel.hpp"
#include "oa/ui/gui_input/tab_order.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {
namespace {

/// Returns the mouse a pointer event comes from.
///
/// @param event a mouse motion or button event
/// @return its `which`: SDL_TOUCH_MOUSEID for one made from a finger
SDL_MouseID event_mouse_id(const SDL_Event& event) noexcept {
    return event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.which : event.button.which;
}

} // namespace

namespace {

/// The button that starts the mission picked on Any Mission.
constexpr std::string_view kCampaignStart = "Start";

/// The actions the match's own wheel handling answers: the zoom, the
/// megamap's wheel, and the build tools' rotate and spacing.
constexpr std::string_view kWheelOwnActions[] = {
    "camera.zoom-in",
    "camera.zoom-out",
    "megamap.open-wheel",
    "megamap.close-wheel",
    "build.rotate-wheel",
    "build.spacing-up",
    "build.spacing-down",
};

/// Tells whether the match's own wheel handling answers an action.
///
/// @param action the action id
/// @return true for the zoom, the megamap's wheel and the build tools' wheel
bool wheel_own_action(std::string_view action) {
    for (const std::string_view own : kWheelOwnActions) {
        if (own == action)
            return true;
    }
    return false;
}

/// Tells whether typed text is the character of the quick key that answered a panel.
///
/// @param text the typed text, UTF-8
/// @param answered the quick key, lowercase, or zero for none
/// @return true for that one character, in either case
bool typed_answered_key(const char* text, int32_t answered) {
    return answered != 0 && text != nullptr && text[0] != '\0' && text[1] == '\0' &&
           std::tolower(static_cast<unsigned char>(text[0])) == answered;
}

} // namespace

void Runtime::handle_sdl_event(SDL_Event& event, bool& running) {
    // The character of a key that ended a middle-click pan types nothing.
    if (camera_->take_dropped_text() &&
        (event.type == SDL_EVENT_TEXT_INPUT || event.type == SDL_EVENT_TEXT_EDITING))
        return;
    // Each key press forgets the quick key the last one answered a panel
    // with; press_match_panel_key records the press's own again.
    if (event.type == SDL_EVENT_KEY_DOWN)
        answered_key_ = 0;
    if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        // SIGTERM with nothing the player can answer, or while --mcp-http is
        // served, leaves as game.quit does. The window's close button still
        // asks. A shown window without --mcp-http asks too.
        if (event.type == SDL_EVENT_QUIT) {
            const char* driver = SDL_GetCurrentVideoDriver();
            const bool hidden = sdl_.window != nullptr &&
                                (SDL_GetWindowFlags(sdl_.window) & SDL_WINDOW_HIDDEN) != 0;
            const bool shown = mcp::window_shown_to_player(
                sdl_.window != nullptr,
                options_.headless_check,
                hidden,
                driver != nullptr ? std::string_view(driver) : std::string_view{}
            );
            if (mcp::system_quit_leaves(shown, mcp::http_serving())) {
                quit_requested_ = true;
                quit_reason_.clear();
                running = false;
                return;
            }
        }
        // Closing the window, or the system's quit while there is one, in a
        // running match asks whether to surrender first, as in 3.1c; every
        // other screen ends the run at once.
        const bool asked = event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED || sdl_.window != nullptr;
        // The extension answers first; one that declines leaves the request
        // to the engine.
        if (asked && call_hook_or_raise<&Extension::close_requested>(extension_, *this))
            return;
        // A page opened over the running match (its load and save pages, its
        // briefing) goes back to the match to ask there; the preferences a
        // match opens stay on it.
        if (asked && match_ && !match_finished_ &&
            (screen_ == Screen::match || return_to_match_for_close())) {
            request_match_close();
            return;
        }
        running = false;
        return;
    }
    // Entering or leaving full screen lays the screen out again at the size
    // the window ends at, which some window systems report only then; so
    // does a change of the window's safe area.
    if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
        event.type == SDL_EVENT_WINDOW_RESIZED || event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN ||
        event.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN ||
        event.type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED) {
        apply_output_mode();
        if (screen_ == Screen::match && match_ && selected_tnt_)
            render_match_surface();
        return;
    }
    // The pointer outside the window has no place on the screen until it
    // comes back. A soft wall puts it back on the edge it crossed, and the
    // view keeps scrolling from that last pixel.
    if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE && !(sticky_soft_wall() && sticky_edge_.holding))
        match_pointer_known_ = false;
    // Leaving the window ends a middle-click pan. The focus event itself
    // still reaches the window.
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        if (photo_ != nullptr)
            photo_->dragging = false;
        std::ignore = middle_pan_take(event);
    }
    if (live_renderer_take_event(event))
        return;
    // The character a quick key types after its press answered a panel over
    // the match goes nowhere, though the panel is closed by then; while the
    // surrender confirmation is up, typing reaches neither the chat line nor
    // a marker's text.
    if (event.type == SDL_EVENT_TEXT_INPUT &&
        (typed_answered_key(event.text.text, std::exchange(answered_key_, 0)) ||
         match_question_open()))
        return;
    if (event.type == SDL_EVENT_TEXT_EDITING && match_question_open())
        return;
    if (event.type == SDL_EVENT_TEXT_INPUT && typing_match_line()) {
        type_match_line(event.text.text);
        return;
    }
    // The input method's composition shows at the chat line's caret until
    // it is committed, as the line will be sent.
    if (event.type == SDL_EVENT_TEXT_EDITING && chat_composing_) {
        chat_composition_ = text_composition_;
        return;
    }
    // The save dialog shows it at the caret of the name being typed, and the
    // battle room at the end of its chat line.
    if (event.type == SDL_EVENT_TEXT_EDITING && save_dialog_open()) {
        compose_save_name(text_composition_);
        return;
    }
    if (event.type == SDL_EVENT_TEXT_EDITING &&
        oa::ui::frontend_multiplayer::multiplayer_compose(text_composition_.c_str()))
        return;
    // A key ends a middle-click pan and runs no command.
    if (event.type == SDL_EVENT_KEY_DOWN && middle_pan_take(event))
        return;
    if (event.type == SDL_EVENT_KEY_DOWN && handle_match_hotkey(event.key))
        return;
    if (event.type == SDL_EVENT_KEY_DOWN && typed_key_hook_ != TypedKeyHook::none) {
        const auto key = SDL_GetKeyFromScancode(event.key.scancode, event.key.mod, false);
        if (key >= 0x20 && key < 0x7f)
            record_typed_key(static_cast<uint8_t>(std::toupper(static_cast<int>(key))));
    }
    // A held Enter's repeats press nothing on these screens: the press that
    // opened one may have come from the same key.
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.repeat &&
        (screen_ == Screen::campaign_end || screen_ == Screen::briefing) &&
        event.key.key == SDLK_RETURN)
        return;
    // A check hands a menu key here without the dispatcher's feed. A match key
    // was fed by the hotkey handler just above, and feeding it again would let
    // a latch go.
    if (event.type == SDL_EVENT_KEY_DOWN && screen_ != Screen::match && !match_key_already_fed_)
        feed_input_actions(event);
    if (event.type == SDL_EVENT_KEY_DOWN && answer_menu_keys(event.key))
        return;
    // A turn of the wheel ends a middle-click pan and does not zoom.
    if (event.type == SDL_EVENT_MOUSE_WHEEL && middle_pan_take(event))
        return;
    // A menu's list, scroll bar or slider under the pointer.
    if (event.type == SDL_EVENT_MOUSE_WHEEL && turn_menu_wheel(event))
        return;
    if (event.type == SDL_EVENT_MOUSE_WHEEL && screen_ == Screen::match) {
        // The menus have nothing a turn moves, and the battle behind one
        // stays as it is. The megamap still closes beside the team menu it
        // opened.
        if (match_paused_ && !(megamap_shown() && megamap_beside_team_menu()))
            return;
        // A turn the bindings give another action is that action's.
        if (take_wheel_actions())
            return;
        // ui.megamap takes the wheel while the Mouse wheel zoom setting is
        // off (megamap_takes_wheel), and over the open megamap whatever the
        // setting is, where the turn that closes it closes it; its open
        // turn answers only with the setting off. Photo mode does not open the
        // megamap: the wheel zooms when that setting is on, and does
        // nothing when it is off. The open and close actions name the
        // direction. The wheel is still taken when neither fired, so it
        // does not zoom the battlefield, nor the one the megamap hides.
        if ((megamap_takes_wheel() || megamap_shown()) && !photo_mode()) {
            if (sdl_.renderer != nullptr && !convert_event_to_frame(sdl_.renderer, event))
                return;
            // One notch is one press. The wheel event opens or closes once.
            const auto wheeled = [&](std::string_view id) {
                for (const oa::ui::key_bindings::ActionEvent& fed : match_action_events()) {
                    if (fed.action == id && fed.phase == oa::ui::key_bindings::Phase::pressed)
                        return true;
                }
                return false;
            };
            if (wheeled("megamap.open-wheel"))
                std::ignore = megamap_wheel(-1.0F, event.wheel.mouse_x, event.wheel.mouse_y);
            else if (wheeled("megamap.close-wheel"))
                std::ignore = megamap_wheel(1.0F, event.wheel.mouse_x, event.wheel.mouse_y);
            return;
        }
        // With the Mouse wheel zoom setting off the wheel does nothing here.
        if (!engine_settings().wheel_zoom || !convert_event_to_frame(sdl_.renderer, event))
            return;
        tell_camera();
        if (const auto turn = TaCamera::input(*this, event))
            std::ignore = camera_->take_wheel(*turn, TaCamera::pointer(event));
        return;
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL && !match_key_already_fed_)
        feed_input_actions(event);
    if (event.type == SDL_EVENT_MOUSE_WHEEL && answer_menu_list_wheel(event.wheel.y))
        return;
    if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        // Headless checks have no renderer and send canvas coordinates.
        if (sdl_.renderer != nullptr && !convert_event_to_frame(sdl_.renderer, event)) {
            if (options_.trace_input)
                std::cerr << "input coordinate conversion failed: " << SDL_GetError() << '\n';
            return;
        }
        // Over a scaled frame the pointer in the black bars around it rests
        // on the frame's edge, where it scrolls the view as at the screen's.
        if (screen_ == Screen::match && scaled_frame_width_ > 0 && match_layout_.width > 0 &&
            match_layout_.height > 0) {
            float& pointer_x =
                event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.x : event.button.x;
            float& pointer_y =
                event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.y : event.button.y;
            pointer_x = std::clamp(pointer_x, 0.0F, static_cast<float>(match_layout_.width - 1));
            pointer_y = std::clamp(pointer_y, 0.0F, static_cast<float>(match_layout_.height - 1));
        }
        const float x = event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.x : event.button.x;
        const float y = event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.y : event.button.y;
        // A move to another pixel hides the ring. A press on its own does not.
        if (event.type == SDL_EVENT_MOUSE_MOTION && oa_layer_ != nullptr)
            oa_layer_->note_family_pointer(x, y);
        // Photo mode keeps the pointer off the match. A motion must not
        // pick a hover, and a press must not select, order, drag a box,
        // scroll by the minimap or press the panel. The wheel zoomed
        // above and returned. The place stays unknown, so the edges do
        // not scroll either. A drag on photo.pan grabs the view, and the
        // middle-click pan still answers its own button when the picture
        // is not held. The cursor follows the pointer, as over the panel.
        if (photo_mode() && screen_ == Screen::match) {
            pointer_x_ = x;
            pointer_y_ = y;
            match_pointer_known_ = false;
            match_pointer_x_ = x;
            match_pointer_y_ = y;
            if (photo_ != nullptr && !photo_picture_held()) {
                const uint8_t pan_button = photo_pan_button();
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && pan_button != 0 &&
                    event.button.button == pan_button && photo_poster_takes_drag()) {
                    photo_poster_drag_begin(x, y);
                } else if (event.type == SDL_EVENT_MOUSE_MOTION && photo_->poster_marking) {
                    photo_poster_drag_move(x, y);
                } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && photo_->poster_marking) {
                    photo_poster_drag_end();
                } else if (
                    event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && pan_button != 0 &&
                    event.button.button == pan_button
                ) {
                    photo_->dragging = true;
                    photo_->drag_moved = false;
                    photo_->drag_x = x;
                    photo_->drag_y = y;
                } else if (event.type == SDL_EVENT_MOUSE_MOTION && photo_->dragging) {
                    const float dx = x - photo_->drag_x;
                    const float dy = y - photo_->drag_y;
                    const float slop = middle_pan::kClickSlop;
                    if (!photo_->drag_moved && dx * dx + dy * dy > slop * slop)
                        photo_->drag_moved = true;
                    if (photo_->drag_moved) {
                        scroll_match_view_by(-static_cast<double>(dx), -static_cast<double>(dy));
                        photo_->drag_x = x;
                        photo_->drag_y = y;
                    }
                } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && photo_->dragging) {
                    photo_->dragging = false;
                    photo_->drag_moved = false;
                }
                std::ignore = middle_pan_take(event);
            } else if (photo_ != nullptr) {
                photo_->dragging = false;
            }
            return;
        }
        // Where the pointer is on the match's screen is known once SDL
        // reports it there (the screen's edges scroll the camera only then);
        // the events the touch controls make for a finger leave it unknown,
        // since a finger is no pointer resting at an edge.
        match_pointer_known_ =
            screen_ == Screen::match && event_mouse_id(event) != SDL_TOUCH_MOUSEID;
        update_pointer(x, y);
        // A hold's button came up. Remember it before any path returns, so the
        // release does not activate and a later click is not swallowed.
        const bool held_release =
            event.type == SDL_EVENT_MOUSE_BUTTON_UP && take_hold_confirm_release();
        // Select boxes and orders; command looks, clears and orders as the
        // right button does. The interface mode decides what each press means.
        const uint8_t select_button = match_select_button();
        const uint8_t command_button = match_command_button();
        // The release of a press that ended a middle-click pan, before a
        // panel or the whiteboard can take it. A left order is given on
        // the release.
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && middle_pan_swallow_button_ != 0 &&
            TaCamera::renumber(event.button.button) == middle_pan_swallow_button_) {
            middle_pan_swallow_button_ = 0;
            return;
        }
        // A zoom the wheel eases goes on about the pointer as it moves.
        if (match_pointer_known_)
            camera_->move_pointer(x, y);
        // Only a left press that acted as it went down (below), on the radar
        // or to place a building, leaves its release nothing to do; any other
        // left press clears that mark.
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == select_button)
            left_press_acted_ = false;
        // An open unit info panel takes a press on it, and the release that
        // ends it, before anything under it; the side column takes none.
        if (unit_info_pointer(event, x, y))
            return;
        // So does the chat line's panel, whose buttons choose who hears it.
        if (chat_panel_pointer(event, x, y))
            return;
        // A key-latch chip takes a press on it, and that press's release,
        // before the panels and the battlefield it lies over.
        if (key_latch_chip_pointer(event, x, y))
            return;
        // The commander placement (setup.commander-warp) takes the pointer
        // first; ui.resource-panel's panel floats over the battlefield and
        // takes it next; ui.build-tools' drag with the snap override key
        // takes a press on an own unit before the battlefield does.
        if (commander_placement_pointer(event, x, y) || resource_panel_pointer(event, x, y) ||
            megamap_pointer(event, x, y) || whiteboard_pointer(event, x, y) ||
            order_drag_pointer(event, x, y) || build_queue_drag_pointer(event, x, y) ||
            formation_pointer(event, x, y))
            return;
        // After the whiteboard, whose middle button places a dot. A pan's
        // press is consumed here, so it selects nothing and gives no order.
        if (middle_pan_take(event))
            return;
        // A press on a HUD button holds it until either button comes up, on
        // whatever screen; the release acts on a HUD button only when the
        // press was on it. On a build button the presses are Build add's and
        // Build remove's, whichever buttons they are on.
        const bool on_build = screen_ == Screen::match && !match_paused_ && !match_finished_ &&
                              hovered_ && match_hud_build_button(*hovered_);
        std::optional<std::size_t> released_hud;
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            released_hud = std::exchange(match_hud_held_, std::nullopt);
        else if (on_build && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            held_build_press_ = {event.button.button, build_press(event.button)};
            if (held_build_press_.press != BuildPress::none)
                match_hud_held_ = hovered_;
        } else if (
            screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            (event.button.button == select_button || event.button.button == command_button)
        )
            match_hud_held_ = hovered_;
        // A left press on self-destruct, or either button's on the surrender
        // question's Yes, starts a hold. The release then activates nothing.
        // Stopping a countdown stays the release's toggle.
        if (screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            (event.button.button == select_button || event.button.button == command_button) &&
            hovered_ && match_hud_ && *hovered_ < match_hud_->layout.gadgets.size()) {
            const auto& pressed_gadget = match_hud_->layout.gadgets[*hovered_];
            const std::string_view pressed_name = pressed_gadget.common.name;
            const std::string_view pressed_action = match_hud_action(pressed_name);
            if (!match_paused_ && event.button.button == select_button &&
                (pressed_action == "SELFD" || pressed_action == "DESTRUCT"))
                (void)start_self_destruct_hold(0, true, select_button, *hovered_);
            else if (match_question_open() && pressed_name == "CHOICE1")
                (void)start_yes_hold(0, true, event.button.button, *hovered_);
        }
        // A press on a scroll bar or its arrow, and the release of a held
        // one, belong to the bar alone.
        if (route_scroll_pointer(event, x, y))
            return;
        // Beside the open in-game menu the right button is still the
        // battlefield's, as in 3.1c, and a radar scroll or mouse look its
        // press starts follows the pointer until the button comes up.
        const bool beside_menu = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                                 event.button.button == command_button &&
                                 right_press_beside_menu(x, y);
        const bool pointer_mode =
            match_ && (match_->state().game.mouse_look_active != 0 ||
                       (oa::sim::gameplay_input::pointer_flags(match_->state().game) &
                        oa::sim::gameplay_input::pointer_radar_scroll) != 0);
        if (screen_ == Screen::match && !match_finished_ &&
            (!match_paused_ || beside_menu || pointer_mode)) {
            record_pointer_event(event);
            if (follow_pointer_modes(event))
                return;
        }
        if (on_build && event.type == SDL_EVENT_MOUSE_BUTTON_UP && released_hud == hovered_) {
            const BuildPress build = event.button.button == held_build_press_.button
                                         ? held_build_press_.press
                                         : build_press(event.button);
            if (build != BuildPress::none && !held_release)
                activate_match_hud(*hovered_, build == BuildPress::add);
            return;
        }
        // A press on a placed HUD region or a touch control is not the
        // battlefield's.
        if (screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            (!match_paused_ || beside_menu) && !match_finished_ && !hovered_ && match_ &&
            !placed_hud_covers(x, y)) {
            // With no command armed, a press on the radar whose button is
            // bound to Minimap scroll or Minimap jump there moves the view
            // and gives no order: by default the left button in the
            // right-click interface and the right one in the left-click
            // interface, the button that does not give orders, as in 3.1c.
            if (press_minimap_view(event.button.button, x, y)) {
                // A select press the radar took leaves its release nothing to do.
                if (event.button.button == select_button)
                    left_press_acted_ = true;
                return;
            }
            // Mouse look and Select type start from the buttons the player
            // gave them. The select button's Select type is its release's.
            if (mouse_look_press(event.button, x, y))
                return;
            if (event.button.button != select_button && select_type_press(event.button, x, y))
                return;
            // The command button keeps its role over the radar too: in the
            // right-click interface it gives the default order there.
            if (event.button.button == command_button) {
                // ui.selection-shortcuts takes the command button's
                // double-click too, while the select button's selects a type.
                SDL_MouseButtonEvent paired = event.button;
                paired.button = select_button;
                const int32_t clicks = event.button.clicks >= 2 ? select_type_clicks(paired) : 1;
                if (!selection_shortcut_double_click(x, y, clicks))
                    handle_match_right_press(x, y, pressed_without_mouse(event.button));
                return;
            }
            if (event.button.button == select_button) {
                // The pick is wanted for what it writes into the Game block
                // (the pointer's unit, armed order and ground); the cursor
                // it returns is not needed.
                std::ignore = pick_match_cursor();
                // Any other left press on the radar acts as it goes down, as
                // 3.1c's does; its release then does nothing.
                if (radar_contains(x, y)) {
                    left_press_acted_ = true;
                    if (!pressed_without_mouse(event.button) && separate_left_click_orders())
                        select_match_unit(x, y, 1);
                    else
                        std::ignore = issue_radar_orders(x, y);
                    return;
                }
                // A building stands where the press went down, as 3.1c places
                // it: a pointer that slides before the button comes up does
                // not move it.
                if (match_command_ == MatchCommand::build && battlefield_contains(x, y)) {
                    left_press_acted_ = true;
                    handle_match_left_click(x, y, event.button.clicks);
                    return;
                }
            }
        }
        if (screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            event.button.button == select_button && !match_paused_ && !match_finished_ &&
            match_command_ == MatchCommand::none && !hovered_ && !radar_contains(x, y) &&
            !placed_hud_covers(x, y) && x >= static_cast<float>(match_layout_.left) &&
            y >= static_cast<float>(match_layout_.top) &&
            x < static_cast<float>(match_layout_.left + match_layout_.battlefield_width()) &&
            y < static_cast<float>(match_layout_.top + match_layout_.battlefield_height())) {
            // The press starts the box on the terrain under the
            // pointer, and it is drawn from this frame on.
            if (const auto ground = match_pointer_ground(x, y))
                match_drag_ = MatchDragBox{*ground, *ground, frontend_tick()};
        }
        if (screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_MOTION && match_drag_)
            track_match_drag();
        if (screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
            event.button.button == select_button) {
            if (match_finished_ || std::exchange(left_press_acted_, false)) {
                match_drag_.reset();
                return;
            }
            if (match_drag_ && !match_drag_is_click()) {
                const bool area_order = match_command_ == MatchCommand::attack ||
                                        match_command_ == MatchCommand::dgun ||
                                        match_command_ == MatchCommand::reclaim ||
                                        match_command_ == MatchCommand::repair;
                note_shared_latch_used(area_order ? 1 : 0);
                consume_sticky_modifiers();
                const bool add = (input_modifiers(ModifierUse::selection) & SDL_KMOD_SHIFT) != 0;
                const auto [from, to] =
                    match_drag_corners(live_viewport(match_camera_x_, match_camera_z_));
                match_drag_.reset();
                if (match_command_ == MatchCommand::attack || match_command_ == MatchCommand::dgun)
                    area_order_units(from.x, from.y, to.x, to.y, "attack");
                else if (match_command_ == MatchCommand::reclaim)
                    area_order_units(from.x, from.y, to.x, to.y, "reclaim");
                else if (match_command_ == MatchCommand::repair)
                    area_order_units(from.x, from.y, to.x, to.y, "repair");
                else
                    box_select_units(from.x, from.y, to.x, to.y, add);
                return;
            }
            match_drag_.reset();
            if (hovered_ && match_hud_) {
                if (released_hud == hovered_ && !held_release)
                    activate_match_hud(*hovered_);
                return;
            }
            if (match_paused_)
                return;
            handle_match_left_click(
                x,
                y,
                event.button.clicks,
                select_type_clicks(event.button),
                !pressed_without_mouse(event.button) && separate_left_click_orders()
            );
            return;
        }
        if (screen_ == Screen::match && event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
            event.button.button == command_button) {
            if (match_finished_)
                return;
            // On a menu's button it presses as the left one does.
            if (match_paused_ && hovered_ && released_hud == hovered_ && !held_release)
                activate_match_hud(*hovered_);
            return;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
            event_button_ = event.button.button == SDL_BUTTON_LEFT ? 1 : 2;
            selected_ = hovered_ && frontend_gadget_pressable(*hovered_)
                            ? static_cast<int32_t>(*hovered_)
                            : -1;
            // A press on a frontend list gives it the keyboard focus.
            if (screen_ != Screen::match && hovered_ &&
                *hovered_ < resources_.layout.gadgets.size() &&
                resources_.layout.gadgets[*hovered_].common.type ==
                    oa::ui::gui_layout::GadgetType::list_box)
                frontend_focus_ = static_cast<int32_t>(*hovered_);
            if (options_.trace_input)
                std::cerr << "input down button=" << static_cast<int>(event.button.button)
                          << " selected=" << selected_ << '\n';
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
            (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)) {
            const auto released = hovered_;
            if (options_.trace_input)
                std::cerr << "input up button=" << static_cast<int>(event.button.button)
                          << " released=" << (released ? std::to_string(*released) : "none")
                          << " selected=" << selected_ << '\n';
            if (released && selected_ == static_cast<int32_t>(*released)) {
                const auto& released_name = resources_.layout.gadgets[*released].common.name;
                if (screen_ == Screen::map_selection && released_name == "MAPNAMES") {
                    select_map_row_at(y);
                    if (event.button.clicks >= 2) {
                        activate();
                        close_map_modal();
                    }
                } else if (
                    (screen_ == Screen::new_campaign || screen_ == Screen::any_mission) &&
                    (released_name == "Campaign" || released_name == "Missions")
                ) {
                    // A press on a NEWGAME.GUI list selects the row under it
                    // and gives the list the focus. A double-click on a row
                    // of the list that stands for Start, Missions where the
                    // screen lists them and Campaign where it does not,
                    // starts it.
                    campaign_setup_focus_ = released_name;
                    const bool picked = select_campaign_list_row(released_name, y);
                    const auto* start_list =
                        screen_ == Screen::new_campaign ? "Campaign" : "Missions";
                    if (picked && released_name == start_list &&
                        event.button.button == SDL_BUTTON_LEFT && event.button.clicks >= 2)
                        start_campaign_setup();
                } else if (screen_ == Screen::campaign_end && released_name == "Missions") {
                    // A press picks the mission under it, and the results stay.
                    // A double-click starts the mission, as Start does.
                    const bool picked = select_campaign_list_row(released_name, y);
                    if (picked && event.button.button == SDL_BUTTON_LEFT &&
                        event.button.clicks >= 2)
                        activate();
                } else {
                    click_selected_frontend_gadget();
                }
            }
            selected_ = -1;
        }
    }
    if (exit_requested_)
        running = false;
}

void Runtime::click_selected_frontend_gadget() {
    const auto& gadget = resources_.layout.gadgets[static_cast<std::size_t>(selected_)];
    const auto& name = gadget.common.name;
    // The button pressed, or Skirmish's mark or colour, takes the keyboard
    // focus and its lit edge, whether the mouse or its letter pressed it. The
    // main menu lights no edge.
    const bool pressed_whole = gadget.common.type == oa::ui::gui_layout::GadgetType::button ||
                               gadget.common.type == oa::ui::gui_layout::GadgetType::hot_surface;
    if (screen_ != Screen::main_menu && pressed_whole &&
        oa::ui::gui_layout::keyboard_focusable(gadget))
        frontend_focus_ = selected_;
    const bool close_after =
        screen_ == Screen::map_selection && (name == "LOAD" || name == "PREVMENU");
    activate();
    if (close_after)
        close_map_modal();
}

/// Reaches the runtime's private menu focus. The stop itself stays on the runtime.
struct MenuKeyboardAccess {

    /// One control of the main menu's order, beside the place the order keeps.
    struct MenuRich {
        Runtime::MenuKeyboardKind kind = Runtime::MenuKeyboardKind::gadget;
        std::string window;  ///< an extension window's name; empty for the rest
        std::string name;    ///< the control's name
        int32_t gadget = -1; ///< the screen's record, or -1
    };

    /// The main menu's order and the controls it was built from.
    struct MainMenuOrder {
        std::vector<MenuRich> rich;         ///< parallel to the candidates
        std::vector<MenuReadingStop> order; ///< the stops, in reading order
    };

    /// Tells whether the stop is outside the screen's own controls.
    ///
    /// @param kind the stop
    /// @return true for an extension's button, the icons, the pill or More maps…
    static bool cross_family(Runtime::MenuKeyboardKind kind) {
        return kind == Runtime::MenuKeyboardKind::extension ||
               kind == Runtime::MenuKeyboardKind::library ||
               kind == Runtime::MenuKeyboardKind::settings ||
               kind == Runtime::MenuKeyboardKind::pill ||
               kind == Runtime::MenuKeyboardKind::more_maps;
    }

    /// Tells whether a screen of the layer is showing.
    ///
    /// @param layer the layer
    /// @param name the screen's name
    /// @return true when its place has area
    static bool layer_screen_shown(const OaLayer& layer, std::string_view name) {
        const LayerScreen* screen = layer.find(name);
        if (screen == nullptr)
            return false;
        const LayerView seen = layer.view();
        const LayerPlacement placed = screen->placement(seen);
        return placed.shown.width > 0 && placed.shown.height > 0;
    }

    /// Maps a rectangle in window pixels onto the canvas.
    ///
    /// An empty picture leaves the rectangle as it was given.
    ///
    /// @param seen what the layer's screens are placed on
    /// @param shown the rectangle, in window pixels
    /// @param[out] x its left column on the canvas
    /// @param[out] y its top row on the canvas
    /// @param[out] width its width on the canvas
    /// @param[out] height its height on the canvas
    static void window_to_canvas(
        const LayerView& seen,
        const oa::ui::display_layout::Rect& shown,
        int32_t& x,
        int32_t& y,
        int32_t& width,
        int32_t& height
    ) {
        if (seen.picture.width <= 0 || seen.picture.height <= 0 || seen.picture_size.x <= 0 ||
            seen.picture_size.y <= 0) {
            x = shown.x;
            y = shown.y;
            width = shown.width;
            height = shown.height;
            return;
        }
        const auto column = [&](int32_t window_x) {
            return static_cast<int32_t>(
                (static_cast<int64_t>(window_x) - seen.picture.x) * seen.picture_size.x /
                seen.picture.width
            );
        };
        const auto row = [&](int32_t window_y) {
            return static_cast<int32_t>(
                (static_cast<int64_t>(window_y) - seen.picture.y) * seen.picture_size.y /
                seen.picture.height
            );
        };
        const int32_t left = column(shown.x);
        const int32_t top = row(shown.y);
        const int32_t right = column(shown.x + shown.width);
        const int32_t bottom = row(shown.y + shown.height);
        x = left;
        y = top;
        width = right > left ? right - left : 0;
        height = bottom > top ? bottom - top : 0;
    }

    /// Appends one candidate and the stop that names it.
    ///
    /// @param[in,out] candidates the controls
    /// @param[in,out] rich the stops, parallel to `candidates`
    /// @param candidate the control
    /// @param item the stop
    static void add_candidate(
        std::vector<MenuCandidate>& candidates,
        std::vector<MenuRich>& rich,
        MenuCandidate candidate,
        MenuRich item
    ) {
        candidates.push_back(std::move(candidate));
        rich.push_back(std::move(item));
    }

    /// The main menu's reading order, from the panel, the extension windows and
    /// the icons.
    ///
    /// @param runtime the runtime
    /// @return the order; empty when the menu has nothing that joins it
    static MainMenuOrder main_menu_order(Runtime& runtime) {
        std::vector<MenuCandidate> candidates;
        std::vector<MenuRich> rich;
        std::vector<MenuPressRect> presses;
        const auto& gadgets = runtime.resources_.layout.gadgets;
        const oa::ui::display_layout::Point origin = runtime.panel_origin();
        const std::string_view credits_name = view_rules::credits_gadget(runtime.mod_profile());
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const auto& gadget = gadgets[index];
            const bool credits = Runtime::tdf_names_equal(gadget.common.name, credits_name);
            const bool focusable = oa::ui::gui_layout::keyboard_focusable(gadget);
            // The credits gadget may take no keyboard focus of its own. It is
            // still the stop after an extension's button, pressed as a click.
            if (!focusable && !credits)
                continue;
            const std::optional<oa::ui::gui_input::Rect> geometry =
                oa::ui::gui_input::gadget_geometry(gadgets, index);
            if (!geometry)
                continue;
            if (const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
                gadget.common.active == 0 || (button != nullptr && button->grayed_out))
                continue;
            MenuCandidate candidate;
            candidate.name = gadget.common.name;
            candidate.x = geometry->left + origin.x;
            candidate.y = geometry->top + origin.y;
            candidate.width = geometry->right - geometry->left + 1;
            candidate.height = geometry->bottom - geometry->top + 1;
            candidate.button = gadget.common.type == oa::ui::gui_layout::GadgetType::button;
            candidate.gadget = true;
            candidate.follows_extension = credits;
            MenuRich item;
            item.kind = Runtime::MenuKeyboardKind::gadget;
            item.name = candidate.name;
            item.gadget = static_cast<int32_t>(index);
            add_candidate(candidates, rich, std::move(candidate), std::move(item));
        }
        const auto sources = runtime.extension_window_sources_;
        for (const auto& slot : sources) {
            if (slot.source == nullptr)
                continue;
            std::vector<ExtensionWindow> listed;
            slot.source(slot.context, runtime, listed);
            for (const ExtensionWindow& window : listed) {
                if (window.press_width > 0 && window.press_height > 0) {
                    presses.push_back(
                        MenuPressRect{
                            window.press_x, window.press_y, window.press_width, window.press_height
                        }
                    );
                }
                for (const ExtensionControl& control : window.controls) {
                    if (control.name.empty())
                        continue;
                    MenuCandidate candidate;
                    candidate.name = control.name;
                    candidate.x = control.x;
                    candidate.y = control.y;
                    candidate.width = control.width;
                    candidate.height = control.height;
                    candidate.visible = control.visible;
                    candidate.enabled = control.enabled;
                    candidate.hidden = control.hidden;
                    candidate.button = control.kind == ExtensionControlKind::button;
                    candidate.shortcut = control.shortcut;
                    MenuRich item;
                    item.kind = Runtime::MenuKeyboardKind::extension;
                    item.window = window.name;
                    item.name = control.name;
                    add_candidate(candidates, rich, std::move(candidate), std::move(item));
                }
            }
        }
        if (Runtime::EngineSettingsMenuHost::button_shown(runtime)) {
            const auto library_at = Runtime::EngineSettingsMenuHost::button_rect(runtime);
            const auto settings_at = Runtime::EngineSettingsMenuHost::settings_button_rect(runtime);
            const auto append = [&](Runtime::MenuKeyboardKind kind,
                                    std::string name,
                                    int32_t x,
                                    int32_t y,
                                    int32_t width,
                                    int32_t height) {
                MenuCandidate candidate;
                candidate.name = name;
                candidate.x = x;
                candidate.y = y;
                candidate.width = width;
                candidate.height = height;
                candidate.button = true;
                candidate.appended = true;
                MenuRich item;
                item.kind = kind;
                item.name = std::move(name);
                add_candidate(candidates, rich, std::move(candidate), std::move(item));
            };
            append(
                Runtime::MenuKeyboardKind::library,
                "library",
                library_at.x,
                library_at.y,
                library_at.width,
                library_at.height
            );
            append(
                Runtime::MenuKeyboardKind::settings,
                "settings",
                settings_at.x,
                settings_at.y,
                settings_at.width,
                settings_at.height
            );
        }
        if (runtime.oa_layer_ != nullptr) {
            LayerScreen* screen = runtime.oa_layer_->find(oa::ui::kit::update_pill_word);
            if (screen != nullptr) {
                const LayerView seen = runtime.oa_layer_->view();
                const LayerPlacement placed = screen->placement(seen);
                if (placed.shown.width > 0 && placed.shown.height > 0) {
                    int32_t x = 0;
                    int32_t y = 0;
                    int32_t width = 0;
                    int32_t height = 0;
                    window_to_canvas(seen, placed.shown, x, y, width, height);
                    MenuCandidate candidate;
                    candidate.name = "pill";
                    candidate.x = x;
                    candidate.y = y;
                    candidate.width = width;
                    candidate.height = height;
                    candidate.button = true;
                    candidate.appended = true;
                    MenuRich item;
                    item.kind = Runtime::MenuKeyboardKind::pill;
                    item.name = std::string(oa::ui::kit::update_pill_word);
                    add_candidate(candidates, rich, std::move(candidate), std::move(item));
                }
            }
        }
        MainMenuOrder built;
        built.order = main_menu_reading_order(candidates, presses);
        built.rich = std::move(rich);
        return built;
    }

    /// The stop the order is on now.
    ///
    /// A landed stop that is still in the order wins. Otherwise a screen record
    /// that is in the order wins, so Return without the ring, which gives the
    /// panel a record, is where the next Tab starts. With neither, it is the
    /// first stop: the one the menu reports as focused and does not draw.
    ///
    /// @param runtime the runtime
    /// @param built the order
    /// @return the stop; 0 when the order is empty or the focus is its first stop
    static std::size_t menu_index(const Runtime& runtime, const MainMenuOrder& built) {
        const auto landed = [&](std::size_t stop) {
            if (stop >= built.order.size() || runtime.menu_keyboard_screen_ != runtime.screen_)
                return false;
            const MenuRich& item = built.rich[built.order[stop].index];
            switch (runtime.menu_keyboard_) {
            case Runtime::MenuKeyboardKind::extension:
                return item.kind == Runtime::MenuKeyboardKind::extension &&
                       item.window == runtime.menu_keyboard_window_ &&
                       item.name == runtime.menu_keyboard_control_;
            case Runtime::MenuKeyboardKind::library:
                return item.kind == Runtime::MenuKeyboardKind::library;
            case Runtime::MenuKeyboardKind::settings:
                return item.kind == Runtime::MenuKeyboardKind::settings;
            case Runtime::MenuKeyboardKind::pill:
                return item.kind == Runtime::MenuKeyboardKind::pill;
            default:
                return false;
            }
        };
        if (cross_family(runtime.menu_keyboard_)) {
            for (std::size_t index = 0; index < built.order.size(); ++index) {
                if (landed(index))
                    return index;
            }
        }
        if (runtime.frontend_focus_ > 0) {
            for (std::size_t index = 0; index < built.order.size(); ++index) {
                const MenuRich& item = built.rich[built.order[index].index];
                if (item.kind == Runtime::MenuKeyboardKind::gadget &&
                    item.gadget == runtime.frontend_focus_)
                    return index;
            }
        }
        return 0;
    }

    /// Tells the layer which of its screens the order has landed on.
    ///
    /// @param runtime the runtime
    /// @param kind the stop
    static void note_stop(Runtime& runtime, Runtime::MenuKeyboardKind kind) {
        if (runtime.oa_layer_ == nullptr)
            return;
        if (kind == Runtime::MenuKeyboardKind::pill)
            runtime.oa_layer_->note_menu_keyboard_stop(oa::ui::kit::update_pill_word);
        else if (kind == Runtime::MenuKeyboardKind::more_maps)
            runtime.oa_layer_->note_menu_keyboard_stop("more-maps");
        else
            runtime.oa_layer_->note_menu_keyboard_stop("");
    }

    /// Lands the order on one stop. The caller rebuilds, so the tree follows.
    ///
    /// @param runtime the runtime
    /// @param item the stop
    static void land_on(Runtime& runtime, const MenuRich& item) {
        runtime.menu_keyboard_ = item.kind;
        runtime.menu_keyboard_screen_ = runtime.screen_;
        runtime.menu_keyboard_window_ = item.window;
        runtime.menu_keyboard_control_ = item.name;
        runtime.menu_keyboard_gadget_ = item.gadget;
        runtime.frontend_focus_ = item.kind == Runtime::MenuKeyboardKind::gadget ? item.gadget : -1;
        note_stop(runtime, item.kind);
    }

    /// Moves the main menu's order by one stop and wraps.
    ///
    /// The first stop is the one the menu already reports. The first Tab leaves
    /// it for the next.
    ///
    /// @param runtime the runtime
    /// @param forward true for Tab, false for Shift+Tab
    static void move_main_menu_reading(Runtime& runtime, bool forward) {
        const MainMenuOrder built = main_menu_order(runtime);
        if (built.order.empty())
            return;
        const std::size_t at = menu_index(runtime, built);
        const std::size_t count = built.order.size();
        const std::size_t landed = forward ? (at + 1U) % count : (at == 0U ? count - 1U : at - 1U);
        land_on(runtime, built.rich[built.order[landed].index]);
    }

    /// Moves the main menu's order by place, as an arrow does, and leaves the
    /// ring as it is.
    ///
    /// @param runtime the runtime
    /// @param way the arrow
    /// @return false when the menu has no stop
    static bool move_main_menu_by_place(Runtime& runtime, MenuReadingWay way) {
        const MainMenuOrder built = main_menu_order(runtime);
        if (built.order.empty())
            return false;
        const std::size_t at = menu_index(runtime, built);
        const std::size_t landed = menu_reading_step(built.order, at, way);
        land_on(runtime, built.rich[built.order[landed].index]);
        return true;
    }

    /// The arrow as a move by place.
    ///
    /// @param direction the arrow
    /// @return the move
    static MenuReadingWay reading_way(oa::ui::gui_input::FocusDirection direction) {
        switch (direction) {
        case oa::ui::gui_input::FocusDirection::previous:
            return MenuReadingWay::left;
        case oa::ui::gui_input::FocusDirection::next:
            return MenuReadingWay::right;
        case oa::ui::gui_input::FocusDirection::up:
            return MenuReadingWay::up;
        case oa::ui::gui_input::FocusDirection::down:
            return MenuReadingWay::down;
        }
        return MenuReadingWay::right;
    }

    /// Presses an extension's button through the pointer path a click uses.
    ///
    /// The point is the control's centre, on the canvas. The press does not go
    /// through the frame's pointer, so it does not hide the ring. A window may
    /// leave a press on its art to the screen's own control under it, as a
    /// click there reaches that control: the screen's control is then pressed.
    ///
    /// @param runtime the runtime
    /// @param place the control
    static void press_extension_at(Runtime& runtime, const MenuReadingStop& place) {
        const float x = static_cast<float>(place.x) + static_cast<float>(place.width) / 2.0F;
        const float y = static_cast<float>(place.y) + static_cast<float>(place.height) / 2.0F;
        const auto send = [&](ScreenInputKind kind) {
            ScreenInput input{};
            input.kind = kind;
            input.button = uint8_t{1};
            input.clicks = uint8_t{1};
            input.x = x;
            input.y = y;
            return runtime.screen_input_taken(input);
        };
        std::ignore = send(ScreenInputKind::pointer_move);
        const bool down = send(ScreenInputKind::pointer_down);
        const bool up = send(ScreenInputKind::pointer_up);
        if (down || up)
            return;
        const oa::ui::display_layout::Point origin = runtime.panel_origin();
        const oa::ui::gui_input::MenuObject menu{runtime.resources_.layout.gadgets, -1};
        const auto under = oa::ui::gui_input::hit_test(
            menu, static_cast<int32_t>(x) - origin.x, static_cast<int32_t>(y) - origin.y
        );
        if (under && *under > 0 && runtime.frontend_gadget_pressable(*under))
            runtime.press_frontend_button(*under);
    }

    /// Presses the main menu's cross-family stop.
    ///
    /// While the player's choice of control does not stand, accept is the
    /// menu's own and leaves the stop. While it stands, accept hides the ring
    /// and presses the stop. The update pill opens the centre from here,
    /// through the same call a press on the pill uses.
    ///
    /// @param runtime the runtime
    /// @param accept true for accept, false for the press action
    /// @return true when the stop answered the key
    static bool press_main_menu_stop(Runtime& runtime, bool accept) {
        if (runtime.screen_ != Screen::main_menu || !cross_family(runtime.menu_keyboard_) ||
            runtime.menu_keyboard_screen_ != runtime.screen_)
            return false;
        if (!runtime.menu_focus_chosen()) {
            if (accept)
                runtime.clear_menu_keyboard();
            return false;
        }
        if (accept && runtime.oa_layer_ != nullptr)
            runtime.oa_layer_->note_family_return();
        const MainMenuOrder built = main_menu_order(runtime);
        if (built.order.empty())
            return true;
        const std::size_t at = menu_index(runtime, built);
        if (at >= built.order.size())
            return true;
        const MenuRich& item = built.rich[built.order[at].index];
        if (item.kind != runtime.menu_keyboard_)
            return true;
        switch (item.kind) {
        case Runtime::MenuKeyboardKind::extension:
            press_extension_at(runtime, built.order[at]);
            return true;
        case Runtime::MenuKeyboardKind::library:
            runtime.open_library(std::nullopt);
            return true;
        case Runtime::MenuKeyboardKind::settings:
            runtime.open_engine_settings_from_menu();
            return true;
        case Runtime::MenuKeyboardKind::pill:
            runtime.open_update_pill_from_order();
            return true;
        default:
            return true;
        }
    }

    /// One stop of map selection's order.
    struct PickerStop {
        bool more_maps = false; ///< More maps…, rather than a record of the panel
        int32_t gadget = -1;    ///< the record; -1 for More maps…
    };

    /// Map selection's order, with More maps… after the list while that button shows.
    ///
    /// @param runtime the runtime
    /// @return the stops
    static std::vector<PickerStop> map_picker_stops(const Runtime& runtime) {
        const auto& gadgets = runtime.resources_.layout.gadgets;
        const std::vector<int32_t> order = oa::ui::gui_input::tab_order(gadgets);
        std::vector<std::string> names;
        names.reserve(order.size());
        for (const int32_t index : order) {
            if (index > 0 && static_cast<std::size_t>(index) < gadgets.size())
                names.push_back(gadgets[static_cast<std::size_t>(index)].common.name);
            else
                names.emplace_back();
        }
        const bool showing =
            runtime.oa_layer_ != nullptr && layer_screen_shown(*runtime.oa_layer_, "more-maps");
        const std::vector<std::string> reading = map_picker_reading_order(names, showing);
        std::vector<PickerStop> stops;
        stops.reserve(reading.size());
        std::size_t cursor = 0;
        for (const std::string& name : reading) {
            if (name == "more-maps") {
                stops.push_back(PickerStop{true, -1});
                continue;
            }
            while (cursor < names.size() && names[cursor] != name)
                ++cursor;
            PickerStop stop;
            if (cursor < order.size())
                stop.gadget = order[cursor++];
            stops.push_back(stop);
        }
        return stops;
    }

    /// The map list's record.
    ///
    /// @param runtime the runtime
    /// @return the record, or -1 when the panel has no map list
    static int32_t map_list_gadget(const Runtime& runtime) {
        const auto& gadgets = runtime.resources_.layout.gadgets;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            if (Runtime::tdf_names_equal(gadgets[index].common.name, "MAPNAMES"))
                return static_cast<int32_t>(index);
        }
        return -1;
    }

    /// Moves map selection's order by one stop and wraps.
    ///
    /// More maps… is the stop after the map list while that button shows.
    ///
    /// @param runtime the runtime
    /// @param forward true for Tab, false for Shift+Tab
    static void move_map_picker_reading(Runtime& runtime, bool forward) {
        const std::vector<PickerStop> stops = map_picker_stops(runtime);
        if (stops.empty())
            return;
        std::size_t at = 0;
        bool found = false;
        if (runtime.menu_keyboard_ == Runtime::MenuKeyboardKind::more_maps &&
            runtime.menu_keyboard_screen_ == runtime.screen_) {
            for (std::size_t index = 0; index < stops.size(); ++index) {
                if (!stops[index].more_maps)
                    continue;
                at = index;
                found = true;
                break;
            }
        }
        if (!found) {
            const int32_t focus = runtime.frontend_focus();
            for (std::size_t index = 0; index < stops.size(); ++index) {
                if (stops[index].more_maps || stops[index].gadget != focus)
                    continue;
                at = index;
                found = true;
                break;
            }
        }
        const std::size_t count = stops.size();
        const std::size_t landed =
            !found ? (forward ? 0U : count - 1U)
                   : (forward ? (at + 1U) % count : (at == 0U ? count - 1U : at - 1U));
        runtime.menu_keyboard_screen_ = runtime.screen_;
        runtime.menu_keyboard_window_.clear();
        if (stops[landed].more_maps) {
            runtime.frontend_focus_ = -1;
            runtime.menu_keyboard_ = Runtime::MenuKeyboardKind::more_maps;
            runtime.menu_keyboard_control_ = "more-maps";
            runtime.menu_keyboard_gadget_ = -1;
            note_stop(runtime, Runtime::MenuKeyboardKind::more_maps);
            return;
        }
        runtime.menu_keyboard_ = Runtime::MenuKeyboardKind::gadget;
        runtime.menu_keyboard_control_.clear();
        runtime.menu_keyboard_gadget_ = stops[landed].gadget;
        runtime.frontend_focus_ = stops[landed].gadget;
        note_stop(runtime, Runtime::MenuKeyboardKind::gadget);
    }
};

void Runtime::clear_menu_keyboard() {
    menu_keyboard_ = MenuKeyboardKind::reported;
    menu_keyboard_screen_ = screen_;
    menu_keyboard_window_.clear();
    menu_keyboard_control_.clear();
    menu_keyboard_gadget_ = -1;
    if (oa_layer_ != nullptr)
        oa_layer_->note_menu_keyboard_stop("");
}

void Runtime::keep_menu_stop_for_return() {
    menu_stop_before_movie_ = MenuStopBeforeMovie{
        menu_keyboard_,
        menu_keyboard_screen_,
        menu_keyboard_window_,
        menu_keyboard_control_,
        menu_keyboard_gadget_,
        frontend_focus_
    };
}

void Runtime::take_back_menu_stop() {
    if (!menu_stop_before_movie_)
        return;
    const MenuStopBeforeMovie stop = std::move(*menu_stop_before_movie_);
    menu_stop_before_movie_.reset();
    // The menu loaded again is the same MAINMENU.GUI, so a record keeps its
    // number.
    const auto records = static_cast<int32_t>(resources_.layout.gadgets.size());
    const auto record = [records](int32_t index) { return index < records ? index : -1; };
    menu_keyboard_ = stop.kind;
    menu_keyboard_screen_ = stop.screen;
    menu_keyboard_window_ = stop.window;
    menu_keyboard_control_ = stop.control;
    menu_keyboard_gadget_ = record(stop.gadget);
    frontend_focus_ = record(stop.focus);
    MenuKeyboardAccess::note_stop(*this, stop.kind);
}

bool Runtime::menu_focus_chosen() const {
    return oa_layer_ != nullptr && oa_layer_->family_focus_chosen();
}

void Runtime::choose_listed_map() {
    if (oa_layer_ != nullptr)
        oa_layer_->note_family_return();
    selected_ = MenuKeyboardAccess::map_list_gadget(*this);
    activate();
    close_map_modal();
    selected_ = -1;
}

bool Runtime::answer_menu_keys(const SDL_KeyboardEvent& key) {
    namespace gui = oa::ui::gui_input;
    namespace bindings = oa::ui::key_bindings;
    const bindings::ActionEvent* accept = fired_action("ui.menu-accept");
    const bindings::ActionEvent* cancel = fired_action("ui.menu-cancel");
    // While the save dialog's name takes typing only a typed line's keys are
    // searched, so its Escape comes as the line's cancel.
    if (cancel == nullptr && save_dialog_open())
        cancel = fired_action("chat.cancel");
    const bindings::ActionEvent* press = fired_action("ui.menu-press");
    const bool accept_down = accept != nullptr && accept->phase == bindings::Phase::pressed;
    const bool press_down = press != nullptr && press->phase == bindings::Phase::pressed;
    if (screen_ == Screen::campaign_end && accept_down) {
        activate_end_panel_default();
        return true;
    }
    if (screen_ == Screen::briefing) {
        if (accept_down && press_briefing_default(false))
            return true;
        if (cancel != nullptr && press_briefing_default(true))
            return true;
    }
    // Page Up and Page Down turn a briefing's pages, and move the campaign
    // end's mission list, whichever control is focused. The chords are the
    // screen actions, so a player's layout can move them.
    const bool screen_page_down = fired_action("ui.screen-page-down") != nullptr;
    const bool screen_page_up = fired_action("ui.screen-page-up") != nullptr;
    if (frontend_has_keyboard() && (screen_page_up || screen_page_down)) {
        if (screen_ == Screen::briefing) {
            page_briefing_text(screen_page_down);
            return true;
        }
        if (screen_ == Screen::campaign_end) {
            page_end_mission_list(screen_page_down);
            return true;
        }
    }
    // Up and Down move the selection of a new campaign's focused list.
    if ((screen_ == Screen::new_campaign || screen_ == Screen::any_mission) &&
        frontend_has_keyboard() &&
        (fired_action("ui.menu-list-up") != nullptr ||
         fired_action("ui.menu-list-down") != nullptr)) {
        step_campaign_list(fired_action("ui.menu-list-down") != nullptr);
        return true;
    }
    // Up and Down move the map list while it holds the focus; from a button
    // they move the focus, below.
    if (screen_ == Screen::map_selection && frontend_has_keyboard() &&
        (fired_action("ui.menu-list-up") != nullptr ||
         fired_action("ui.menu-list-down") != nullptr) &&
        step_map_list(fired_action("ui.menu-list-down") != nullptr))
        return true;
    if (frontend_has_keyboard()) {
        const bool tab_next = fired_action("ui.menu-focus-next") != nullptr;
        const bool tab_previous = fired_action("ui.menu-focus-previous") != nullptr;
        if (tab_next || tab_previous) {
            // Tab and Shift+Tab show the ring. The main menu walks across the
            // panel, an extension's buttons and the icons. Map selection puts
            // More maps… after the list. Every other screen follows its own order.
            if (oa_layer_ != nullptr)
                oa_layer_->note_family_tab();
            if (screen_ == Screen::main_menu)
                MenuKeyboardAccess::move_main_menu_reading(*this, tab_next);
            else if (screen_ == Screen::map_selection)
                MenuKeyboardAccess::move_map_picker_reading(*this, tab_next);
            else
                move_frontend_tab(tab_next);
            rebuild_surface();
            return true;
        }
        int32_t menu_key = 0;
        if (fired_action("ui.menu-focus-left") != nullptr)
            menu_key = gui::key_code::left;
        else if (fired_action("ui.menu-focus-right") != nullptr)
            menu_key = gui::key_code::right;
        else if (
            fired_action("ui.menu-focus-up") != nullptr ||
            fired_action("ui.menu-list-up") != nullptr
        )
            menu_key = gui::key_code::up;
        else if (
            fired_action("ui.menu-focus-down") != nullptr ||
            fired_action("ui.menu-list-down") != nullptr
        )
            menu_key = gui::key_code::down;
        else if (fired_action("ui.screen-page-up") != nullptr)
            menu_key = gui::key_code::page_up;
        else if (fired_action("ui.screen-page-down") != nullptr)
            menu_key = gui::key_code::page_down;
        else if (fired_action("ui.screen-home") != nullptr)
            menu_key = gui::key_code::home;
        else if (fired_action("ui.screen-end") != nullptr)
            menu_key = gui::key_code::end;
        const auto focus = frontend_focus();
        const auto& gadgets = resources_.layout.gadgets;
        const oa::ui::gui_layout::Gadget* focused = nullptr;
        if (focus > 0 && static_cast<std::size_t>(focus) < gadgets.size())
            focused = &gadgets[static_cast<std::size_t>(focus)];
        const bool ring = oa_layer_ != nullptr && oa_layer_->family_ring_shown();
        gui::FocusKeyQuery query;
        query.gadget = focused;
        query.key = menu_key;
        query.ring_shown = ring;
        const gui::FocusKeyEffect effect =
            menu_key != 0 ? gui::focus_key_action(query) : gui::FocusKeyEffect::unhandled;
        switch (effect) {
        case gui::FocusKeyEffect::scroll_back:
            nudge_focused_scroll(0);
            return true;
        case gui::FocusKeyEffect::scroll_forward:
            nudge_focused_scroll(1);
            return true;
        case gui::FocusKeyEffect::scroll_page_back:
            nudge_focused_scroll(2);
            return true;
        case gui::FocusKeyEffect::scroll_page_forward:
            nudge_focused_scroll(3);
            return true;
        case gui::FocusKeyEffect::scroll_home:
            nudge_focused_scroll(4);
            return true;
        case gui::FocusKeyEffect::scroll_end:
            nudge_focused_scroll(5);
            return true;
        case gui::FocusKeyEffect::list_previous:
        case gui::FocusKeyEffect::list_next:
            if (focused != nullptr && tdf_names_equal(focused->common.name, "GAMES")) {
                std::ignore = step_load_game_list(effect == gui::FocusKeyEffect::list_next);
            } else if (screen_ == Screen::campaign_end) {
                step_end_mission_list(effect == gui::FocusKeyEffect::list_next, 1);
            } else if (focused != nullptr) {
                std::ignore = step_frontend_list_row(
                    focused->common.name, effect == gui::FocusKeyEffect::list_next
                );
                rebuild_surface();
            }
            return true;
        case gui::FocusKeyEffect::colour_forward:
        case gui::FocusKeyEffect::colour_back:
            if (focus > 0) {
                const auto kept = frontend_focus_;
                press_frontend_button(
                    static_cast<std::size_t>(focus),
                    effect == gui::FocusKeyEffect::colour_forward ? 1 : 2
                );
                if (screen_ == Screen::skirmish && frontend_focus_ != kept)
                    set_frontend_focus(kept);
            }
            return true;
        default:
            break;
        }
        // Left and Right leave the campaign end's mission list for its buttons,
        // where Up and Down pick a mission.
        const bool from_button = focus < 0 || focused == nullptr ||
                                 focused->common.type == oa::ui::gui_layout::GadgetType::button ||
                                 screen_ == Screen::campaign_end;
        std::optional<gui::FocusDirection> direction;
        if (from_button && fired_action("ui.menu-focus-left") != nullptr)
            direction = gui::FocusDirection::previous;
        else if (from_button && fired_action("ui.menu-focus-right") != nullptr)
            direction = gui::FocusDirection::next;
        else if (
            from_button && (fired_action("ui.menu-focus-up") != nullptr ||
                            fired_action("ui.menu-list-up") != nullptr)
        )
            direction = gui::FocusDirection::up;
        else if (
            from_button && (fired_action("ui.menu-focus-down") != nullptr ||
                            fired_action("ui.menu-list-down") != nullptr)
        )
            direction = gui::FocusDirection::down;
        if (direction) {
            // An arrow moves the focus and leaves the ring as it is. On the
            // main menu, once the ring is showing, it moves across the same
            // stops Tab does. From More maps… it returns to the map list.
            if (screen_ == Screen::main_menu && ring &&
                MenuKeyboardAccess::move_main_menu_by_place(
                    *this, MenuKeyboardAccess::reading_way(*direction)
                )) {
                rebuild_surface();
                return true;
            }
            if (screen_ == Screen::map_selection && menu_keyboard_ == MenuKeyboardKind::more_maps &&
                menu_keyboard_screen_ == screen_) {
                const int32_t list = MenuKeyboardAccess::map_list_gadget(*this);
                clear_menu_keyboard();
                if (ring && list > 0)
                    frontend_focus_ = list;
                else
                    move_frontend_focus(*direction);
                rebuild_surface();
                return true;
            }
            if (menu_keyboard_screen_ == screen_ &&
                MenuKeyboardAccess::cross_family(menu_keyboard_))
                clear_menu_keyboard();
            move_frontend_focus(*direction);
            rebuild_surface();
            return true;
        }
        // Return is the screen's own button, as in 3.1c, until Tab or a
        // gamepad's D-pad has put the ring on a control: then it presses that
        // control. Space presses the focused button either way; a gamepad's A
        // and Menu send Return. Return on a chosen control that is not a
        // button presses the screen's own as well.
        const bool chosen = menu_focus_chosen();
        if (accept_down && !chosen && press_screen_enter_button())
            return true;
        if ((accept_down || press_down) && press_frontend_focus_action(accept_down))
            return true;
        if (accept_down && chosen && press_screen_enter_button())
            return true;
    }
    if (cancel != nullptr) {
        if (screen_ == Screen::main_menu) {
            // The main menu itself does nothing with Escape, as in 3.1c: EXIT
            // and closing the window end the program.
        } else if (screen_ == Screen::campaign_end) {
            // Skirmishes and network games use the same screen but keep their scores up.
            // One press leaves the results: not the repeats of the press that showed them.
            const auto* options = endgame_game_options();
            const auto* world = endgame_world();
            if (cancel->phase == bindings::Phase::pressed && world != nullptr &&
                world->game.endgame_state >= OA_ENDGAME_PANEL && options != nullptr &&
                options->kind == oa::data::campaign::SessionKind::campaign)
                load(Screen::main_menu);
        } else if (screen_ == Screen::map_selection)
            close_map_modal();
        else if (screen_ == Screen::match) {
            // A finished match leaves for the end screen on its own. Escape
            // closes an open menu; it opens one only with the Escape opens
            // the game menu setting and nothing else to cancel (the match's
            // keys), and a held key's repeats do nothing more.
            if (!match_finished_ && match_paused_ && cancel->phase == bindings::Phase::pressed)
                escape_match_menu();
        } else if (screen_ == Screen::load_game)
            // As CANCEL does: a dialog opened over a paused match returns to it.
            leave_load_dialog();
        // Every other screen presses its own way back, sound and all: Previous
        // Menu, and OK on the Options and their pages.
        else if (!press_panel_escape_default())
            load(Screen::main_menu);
        return true;
    }
    // Any other key may be the quick key of one of the panel's buttons, or the
    // letter marked in a button's label.
    return frontend_has_keyboard() &&
           (press_frontend_shown_letter(key) || press_frontend_gui_action(key));
}

bool Runtime::take_wheel_actions() {
    namespace keys = oa::ui::key_bindings;
    // Copied: an action may change the page, and a new page clears the events.
    const std::span<const keys::ActionEvent> fired = match_action_events();
    const std::vector<keys::ActionEvent> events(fired.begin(), fired.end());
    // The dispatcher keeps a winner for each target, so the zoom's chord can
    // answer beside another action's. The chord naming more modifiers takes
    // the turn; a tie goes to the other action, which the player bound.
    int own_rank = -1;
    int other_rank = -1;
    for (const keys::ActionEvent& fed : events) {
        if (fed.phase != keys::Phase::pressed || fed.chord.kind != keys::TriggerKind::wheel)
            continue;
        int& best = wheel_own_action(fed.action) ? own_rank : other_rank;
        best = std::max(best, keys::rank(fed.chord));
    }
    if (other_rank < 0 || own_rank > other_rank)
        return false;
    for (const keys::ActionEvent& fed : events) {
        if (fed.phase != keys::Phase::pressed || fed.chord.kind != keys::TriggerKind::wheel ||
            wheel_own_action(fed.action))
            continue;
        // One press for each notch the dispatcher reported, as a key's.
        press_match_action(fed.action);
    }
    return true;
}

bool Runtime::answer_menu_list_wheel(float wheel_y) {
    if (wheel_y == 0.0F)
        return false;
    const bool up = fired_action("ui.menu-list-up") != nullptr;
    const bool down = fired_action("ui.menu-list-down") != nullptr;
    if (!up && !down)
        return false;
    const int direction = down ? 1 : -1;
    if (screen_ == Screen::map_selection && !bound_map_names_.empty()) {
        const auto next = std::clamp<int32_t>(
            static_cast<int32_t>(modal_map_index_) + direction,
            0,
            static_cast<int32_t>(bound_map_names_.size() - 1U)
        );
        preview_map_index(static_cast<std::size_t>(next));
        return true;
    }
    if (screen_ == Screen::any_mission && !campaign_mission_files_.empty()) {
        const auto next = std::clamp<int32_t>(
            static_cast<int32_t>(selected_mission_index_) + direction,
            0,
            static_cast<int32_t>(campaign_mission_files_.size() - 1U)
        );
        selected_mission_index_ = static_cast<std::size_t>(next);
        if (selected_mission_index_ < campaign_mission_first_visible_)
            campaign_mission_first_visible_ = selected_mission_index_;
        select_frontend_list_row("Missions", selected_mission_index_);
        rebuild_surface();
        return true;
    }
    return false;
}

namespace {

// The character a key types on a frontend screen, in lower case, or 0: a key
// with Ctrl, Alt or the system key down types none, and a held key's repeats
// press nothing more.
int typed_letter(const SDL_KeyboardEvent& key) {
    if (key.repeat || (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0 ||
        key.key == SDLK_UNKNOWN || key.key >= SDLK_DELETE)
        return 0;
    return std::tolower(static_cast<int>(key.key));
}

} // namespace

bool Runtime::press_frontend_shown_letter(const SDL_KeyboardEvent& key) {
    const auto typed = typed_letter(key);
    if (typed == 0)
        return false;
    const auto shows = [typed](int8_t quick_key) {
        return quick_key != 0 && std::tolower(static_cast<unsigned char>(quick_key)) == typed;
    };
    const auto& gadgets = resources_.layout.gadgets;
    for (const auto& gadget : gadgets) {
        if (gadget.common.active == 0)
            continue;
        const auto* target = &gadget;
        if (const auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields)) {
            target = shows(label->quick_key) ? widget(label->link) : nullptr;
        } else if (
            const auto* own = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
            own == nullptr || !shows(own->quick_key) || key_table_letter(gadget.common.name, typed)
        ) {
            continue;
        }
        const auto* button = target != nullptr
                                 ? std::get_if<oa::ui::gui_layout::ButtonFields>(&target->fields)
                                 : nullptr;
        if (button == nullptr || target->common.active == 0 || button->grayed_out)
            continue;
        answered_key_ = static_cast<int32_t>(typed);
        press_frontend_button(static_cast<std::size_t>(target - gadgets.data()));
        return true;
    }
    return false;
}

bool Runtime::press_frontend_gui_action(const SDL_KeyboardEvent& key) {
    namespace bindings = oa::ui::key_bindings;
    const bindings::ActionEvent* gui = nullptr;
    for (const bindings::ActionEvent& fed : match_action_events()) {
        if (fed.phase == bindings::Phase::pressed && fed.action.starts_with("gui.")) {
            gui = &fed;
            break;
        }
    }
    if (gui == nullptr)
        return false;
    const auto note_answered = [&] {
        if (key.key > 0 && key.key < 0x7F)
            answered_key_ = static_cast<int32_t>(std::tolower(static_cast<int>(key.key)));
    };
    const bool plain_letter =
        gui->chord.kind == bindings::TriggerKind::character && gui->chord.modifiers == 0;
    const auto& gadgets = resources_.layout.gadgets;
    if (plain_letter) {
        const auto typed = typed_letter(key);
        if (typed == 0)
            return false;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const auto& gadget = gadgets[index];
            const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
            if (gadget.common.active == 0 || button == nullptr || button->grayed_out ||
                button->quick_key == 0 ||
                std::tolower(static_cast<unsigned char>(button->quick_key)) != typed)
                continue;
            note_answered();
            press_frontend_button(index);
            return true;
        }
    }
    // A letter no button shows, and a rebound chord, press the button of the
    // action the key started.
    for (const std::string& stem : menu_gui_stems_) {
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const auto& gadget = gadgets[index];
            const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
            if (gadget.common.active == 0 || button == nullptr || button->grayed_out)
                continue;
            if (gui_action_id(stem, gadget.common.name) != gui->action)
                continue;
            note_answered();
            press_frontend_button(index);
            return true;
        }
    }
    return false;
}

bool Runtime::press_frontend_focus_action(bool accept) {
    if (MenuKeyboardAccess::press_main_menu_stop(*this, accept))
        return true;
    // More maps… opens from the bound Accept and Press, through the same call
    // a press on the button uses. While the player's choice of it does not
    // stand, neither key opens the browser.
    if (screen_ == Screen::map_selection && menu_keyboard_ == MenuKeyboardKind::more_maps &&
        menu_keyboard_screen_ == screen_) {
        if (!menu_focus_chosen())
            return false;
        if (accept && oa_layer_ != nullptr)
            oa_layer_->note_family_return();
        open_more_maps_from_order();
        return true;
    }
    // A panel with no focus reports its first stop, which Return presses.
    // Space needs an actual focus, but for the main menu, which gives it its
    // opening one as it gives Return.
    const auto focus = accept ? announced_frontend_focus() : frontend_focus();
    if (focus < 0)
        return !accept && press_main_menu_opening_focus();
    const auto index = static_cast<std::size_t>(focus);
    const auto& gadget = resources_.layout.gadgets[index];
    // Space on the list that stands for the screen's own button, a new
    // campaign's Campaign, any mission's Missions or the map picker's names,
    // presses that button, as a double press on a row does.
    if (!accept && gadget.common.active != 0 &&
        gadget.common.type == oa::ui::gui_layout::GadgetType::list_box) {
        const std::string_view stands = screen_ == Screen::new_campaign    ? "Campaign"
                                        : screen_ == Screen::any_mission   ? "Missions"
                                        : screen_ == Screen::map_selection ? "MAPNAMES"
                                                                           : "";
        return tdf_names_equal(gadget.common.name, stands) && press_screen_enter_button();
    }
    const auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
    if (gadget.common.active == 0 || button == nullptr || button->grayed_out)
        return false;
    // Return hides the ring. Space presses and leaves it shown, as the kit does.
    if (accept && oa_layer_ != nullptr)
        oa_layer_->note_family_return();
    press_frontend_button(index);
    return true;
}

void Runtime::press_frontend_button(std::size_t index, int32_t button) {
    // The screens' handlers read the selected gadget or the one under the
    // pointer; a screen that stays up then has the gadget under the pointer
    // hovered again, with its help.
    const auto pointer_hover = hovered_;
    event_button_ = button;
    selected_ = static_cast<int32_t>(index);
    hovered_ = index;
    click_selected_frontend_gadget();
    selected_ = -1;
    if (hovered_ == index) {
        hovered_ = pointer_hover;
        refresh_help_text();
    }
}

bool Runtime::press_panel_default(std::string_view name) {
    const auto& gadgets = resources_.layout.gadgets;
    if (name.empty())
        return false;
    for (std::size_t index = 1; index < gadgets.size(); ++index) {
        if (!tdf_names_equal(gadgets[index].common.name, name))
            continue;
        if (gadgets[index].common.active == 0 || !frontend_gadget_pressable(index))
            return false;
        if (oa_layer_ != nullptr)
            oa_layer_->note_family_return();
        press_frontend_button(index);
        return true;
    }
    return false;
}

bool Runtime::press_screen_enter_button() {
    // A page of the Options closes and leaves the Options up.
    if (close_options_page())
        return true;
    // Select Map names its list, whose press chooses the map picked in it.
    if (screen_ == Screen::map_selection) {
        if (MenuKeyboardAccess::map_list_gadget(*this) < 0)
            return false;
        clear_menu_keyboard();
        choose_listed_map();
        return true;
    }
    // Any Mission's file names none; its lists start with Start, as New
    // Campaign does.
    if (screen_ == Screen::any_mission)
        return press_panel_default(kCampaignStart);
    const auto& gadgets = resources_.layout.gadgets;
    if (gadgets.empty())
        return false;
    namespace gui = oa::ui::gui_input;
    const auto name = gui::panel_key_default(gadgets, gui::PanelKey::enter);
    if (!name.empty())
        return press_panel_default(name);
    // The main menu gives Enter to its opening focus. A pointer move ends
    // a Tab choice even though the gadget stays focused for the next Tab.
    return press_main_menu_opening_focus();
}

bool Runtime::press_main_menu_opening_focus() {
    const auto& gadgets = resources_.layout.gadgets;
    if (screen_ != Screen::main_menu || gadgets.empty())
        return false;
    const auto* panel = std::get_if<oa::ui::gui_layout::PanelFields>(&gadgets.front().fields);
    return panel != nullptr && press_panel_default(panel->default_focus);
}

bool Runtime::press_panel_escape_default() {
    namespace gui = oa::ui::gui_input;
    return press_panel_default(
        gui::panel_key_default(resources_.layout.gadgets, gui::PanelKey::escape)
    );
}

bool Runtime::frontend_gadget_pressable(std::size_t index) const {
    if (index >= resources_.layout.gadgets.size())
        return false;
    const auto* button =
        std::get_if<oa::ui::gui_layout::ButtonFields>(&resources_.layout.gadgets[index].fields);
    return button == nullptr || !button->grayed_out;
}

void Runtime::record_typed_key(uint8_t key) {
    std::copy(typed_keys_.begin() + 1, typed_keys_.end(), typed_keys_.begin());
    typed_keys_.back() = key;
    switch (typed_key_hook_) {
    case TypedKeyHook::skirmish_players:
        skirmish::handle_player_count_code(
            state_, skirmish_settings_, preferences_, skirmish_ui_, typed_keys_, *this, *this
        );
        break;
    case TypedKeyHook::single_player_code:
        check_single_player_code();
        break;
    case TypedKeyHook::none:
        return;
    }
    rebuild_surface();
}

void Runtime::show_unsupported(std::string_view message) {
    status_ = std::string(message);
    std::cerr << "unsupported operation: " << message << '\n';
    if (sdl_.window != nullptr) {
        // The box needs the pointer; full screen holds it again once the
        // box has closed and the window has the focus back. Window edge
        // forgets its hold, so a sticky edge holds again only from inside
        // and Capture asks for the grab again.
        forget_sticky_edge();
        release_pointer(sdl_.window);
        SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_INFORMATION, "Open Annihilation", status_.c_str(), sdl_.window
        );
        keep_pointer_on_screen(sdl_.window);
    }
}

bool Runtime::play_alternate_sound(std::string_view sound) {
    if (options_.mute || options_.headless_check)
        return false;
    const auto selection = oa::audio::game_audio::select_alternate(
        audio_registry_, sound, false, sound_playback_state()
    );
    if (selection.status != oa::audio::game_audio::SelectionStatus::selected ||
        selection.sound == nullptr)
        return false;
    // The route's loop stops as the new one starts, whether or not it does.
    std::string error;
    menu_music_playing_ = audio_player_.start_loop_resource(selection.sound->resource, error);
    if (!menu_music_playing_)
        std::cerr << "menu BGM unavailable: " << error << '\n';
    return menu_music_playing_;
}

void Runtime::play_menu_sound(menu::Sound sound) {
    play_ui_sound(menu::resource_name(sound), 0);
}

void Runtime::take_movie_event(void* context, const SDL_Event& event) {
    auto& runtime = *static_cast<Runtime*>(context);
    // A change of focus during the movie is noted, so that the menu's loop
    // stays held after it when the application has gone inactive.
    runtime.note_window_activation(event);
    // The movie player does not hand its events on, so whether Alt+Enter
    // took one does not matter. A render event is noted for the next
    // render(); the movie's own texture may go with a reset device, which
    // ends the movie as any failed upload does.
    if (runtime.take_render_event(event))
        return;
    std::ignore = runtime.take_full_screen_event(event);
}

void Runtime::play_movie_resource(std::string_view filename) {
    // A movie is a plain file name in the Data folder: one that names a
    // folder, a drive or a parent is not opened.
    if (filename.empty() || filename == "." || filename == ".." ||
        filename.find_first_of("/\\:") != std::string_view::npos) {
        status_ = "movie unavailable: " + std::string(filename) + " is not a file name";
        return;
    }
    // A mod folder's movie replaces the game folder's.
    const auto found = game_path("Data/" + std::string(filename));
    const auto path = found ? *found : options_.game_dir / "Data" / filename;
    auto opened = oa::media::IntroPlayer::open(path);
    if (!opened) {
        status_ = "movie unavailable: " + opened.error;
    } else {
        oa::media::PlaybackOptions playback;
        playback.headless_check = options_.headless_check;
        playback.frame_limit = options_.frame_limit.value_or(0);
        playback.play_audio = !options_.mute && !options_.headless_check;
        playback.window = sdl_.window;
        playback.renderer = sdl_.renderer;
        // Alt+Enter switches full screen during the movie as it does in the
        // game.
        playback.hooks.context = this;
        playback.hooks.window_event = take_movie_event;
        // The menu's loop is silent under the movie and plays on from where
        // it was after it, unless the application is inactive by then.
        audio_player_.hold_loop(true);
        const auto result = opened.player->play(playback);
        audio_player_.hold_loop(!application_active_);
        if (!result.ok())
            status_ = "movie playback failed: " + result.error;
    }
    apply_output_mode();
}

} // namespace oa::app
