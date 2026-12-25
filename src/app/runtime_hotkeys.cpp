// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match hotkeys, selection commands and overlays.
#include "oa/app/runtime.hpp"
#include "console_actions.hpp"
#include "gui_actions.hpp"
#include "panel_first_draw.hpp"
#include "photo_state.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/app/view_rules.hpp"
#include "oa/data/languages/translation.hpp"
#include "oa/present/game_text.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/app/hook_call.hpp"
#include "oa/ui/decoded.hpp"
#include "engine_settings_state.hpp"
#include "match_models.hpp"
#include "oa_layer.hpp"
#include "oa/sim/speed.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/console/hotkeys.hpp"
#include "oa/ui/hud/chat_panel.hpp"
#include "oa/ui/hud/order_panel.hpp"
#include "oa/ui/hud/unit_info.hpp"
#include "oa/ui/gui_input/gadget_panel.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {

namespace keys = oa::ui::key_bindings;

bool photo_match_command(std::string_view id) noexcept {
    return id == "game.menu" || id == "game.pause" || id == "game.speed-up" ||
           id == "game.speed-down" || id == "camera.follow" || id == "camera.follow-previous" ||
           id == "camera.centre" || id == "camera.classic-view" || id == "camera.unlocked" ||
           id == "camera.zoom-in-key" || id == "camera.zoom-out-key" || id == "camera.zoom-reset";
}

namespace {

/// The squad or page number at the end of an action id, or 0.
///
/// `build.page-next` is not a numbered page: the id must be the prefix and
/// one digit.
///
/// @param id the action id
/// @param prefix the part before the digit
/// @return 1 through 9, or 0
int action_number(std::string_view id, std::string_view prefix) {
    if (!id.starts_with(prefix) || id.size() != prefix.size() + 1)
        return 0;
    const char digit = id.back();
    if (digit < '1' || digit > '9')
        return 0;
    return digit - '0';
}

/// Whether a repeat of this action still changes the speed, the page or the zoom,
/// or steps a Brain Lab match.
///
/// @param id the action id
/// @return true for the speed, page and zoom-key actions
bool answers_repeat(std::string_view id) {
    return id == "game.speed-up" || id == "game.speed-down" || id == "build.page-next" ||
           id == "build.page-previous" || id == "camera.zoom-in-key" ||
           id == "camera.zoom-out-key" || id == "photo.zoom-in" || id == "photo.zoom-out" ||
           id == "photo.turn-left" || id == "photo.turn-right" || id == "photo.tilt-up" ||
           id == "photo.tilt-down" || id == "photo.shutter-back" || id == "photo.shutter-on" ||
           id == "photo.mark-left" || id == "photo.mark-right" || id == "photo.mark-up" ||
           id == "photo.mark-down" || id == "watch.lab-step";
}

/// The build cell at the end of `build.cell-N`, or 0.
///
/// One or two digits, 1 through 12. `build.cell-next` is not a cell.
///
/// @param id the action id
/// @return 1 through 12, or 0
int build_cell_number(std::string_view id) {
    constexpr std::string_view prefix = "build.cell-";
    if (!id.starts_with(prefix))
        return 0;
    const std::string_view tail = id.substr(prefix.size());
    if (tail.empty() || tail.size() > 2)
        return 0;
    int cell = 0;
    for (const char digit : tail) {
        if (digit < '0' || digit > '9')
            return 0;
        cell = cell * 10 + (digit - '0');
    }
    if (cell < 1 || cell > 12)
        return 0;
    return cell;
}

/// The pressed event whose id is one of `ids`.
///
/// @param events the current event's action events
/// @param ids the ids to answer now
/// @return that event, or null
const keys::ActionEvent* find_pressed(
    std::span<const keys::ActionEvent> events, std::initializer_list<std::string_view> ids
) {
    for (const keys::ActionEvent& fed : events) {
        if (fed.phase != keys::Phase::pressed)
            continue;
        for (const std::string_view id : ids) {
            if (fed.action == id)
                return &fed;
        }
    }
    return nullptr;
}

/// The pressed console action in this event, when one has a key code.
///
/// @param events the current event's action events
/// @return that event, or null
const keys::ActionEvent* find_console_press(std::span<const keys::ActionEvent> events) {
    for (const keys::ActionEvent& fed : events) {
        if (fed.phase != keys::Phase::pressed)
            continue;
        if (console_code(fed.action))
            return &fed;
    }
    return nullptr;
}

/// Whether a group's select or add key went down in this event.
///
/// @param events the current event's action events
/// @return true when one of them is a group's key
bool group_key_pressed(std::span<const keys::ActionEvent> events) {
    for (const keys::ActionEvent& fed : events) {
        if (fed.phase != keys::Phase::pressed)
            continue;
        if (action_number(fed.action, "group.select-") != 0 ||
            action_number(fed.action, "group.add-") != 0)
            return true;
    }
    return false;
}

/// Whether a key is a modifier's own: Shift, Ctrl, Alt or the system key.
///
/// @param scancode the key's place
/// @return true for either of each
bool modifier_key(SDL_Scancode scancode) {
    return scancode == SDL_SCANCODE_LSHIFT || scancode == SDL_SCANCODE_RSHIFT ||
           scancode == SDL_SCANCODE_LCTRL || scancode == SDL_SCANCODE_RCTRL ||
           scancode == SDL_SCANCODE_LALT || scancode == SDL_SCANCODE_RALT ||
           scancode == SDL_SCANCODE_LGUI || scancode == SDL_SCANCODE_RGUI;
}

/// Whether this repeat is an action that still answers while held.
///
/// @param events the current event's action events
/// @return true when one of those actions repeated
bool repeats_speed_or_page(std::span<const keys::ActionEvent> events) {
    for (const keys::ActionEvent& fed : events) {
        if (fed.phase == keys::Phase::repeated && answers_repeat(fed.action))
            return true;
    }
    return false;
}

// The unit info panel's control that shows the unit's picture, and the one
// that closes it.
constexpr const char* kUnitInfoPicture = "HOTR";
constexpr const char* kUnitInfoDone = "DONE";
// The art the unit info panel's face and button come from.
constexpr const char* kUnitInfoArt = "anims/commongui.gaf";
// Height of a statistic label the unit info panel adds: one line of the GUI
// font.
constexpr int16_t kUnitInfoLabelHeight = 12;

} // namespace

bool Runtime::press_shown_panel_action(std::string_view id, keys::Phase phase) {
    // While the unit info panel is open the side column's buttons take no
    // key, as they take no press.
    if (phase != keys::Phase::pressed || !match_hud_ || unit_info_panel_)
        return false;
    const auto& gadgets = match_hud_->layout.gadgets;
    const bool registry = id.starts_with("order.") || id.starts_with("panel.");
    if (registry) {
        const oa::data::input_actions::Action* entry = oa::data::input_actions::find(id);
        if (entry == nullptr || entry->gadget.empty())
            return false;
        for (std::size_t gadget_index = 0; gadget_index < gadgets.size(); ++gadget_index) {
            if (!std::holds_alternative<oa::ui::gui_layout::ButtonFields>(
                    gadgets[gadget_index].fields
                ))
                continue;
            if (order_action_id(gadgets[gadget_index].common.name) != id)
                continue;
            activate_match_hud(gadget_index);
            return true;
        }
        return false;
    }
    if (!id.starts_with("gui."))
        return false;
    const std::string shown = shown_hud_stem();
    if (shown.empty())
        return false;
    for (std::size_t gadget_index = 0; gadget_index < gadgets.size(); ++gadget_index) {
        if (!std::holds_alternative<oa::ui::gui_layout::ButtonFields>(gadgets[gadget_index].fields))
            continue;
        const std::string_view name = gadgets[gadget_index].common.name;
        if (!order_action_id(name).empty())
            continue;
        if (gui_action_id(shown, name) != id)
            continue;
        activate_match_hud(gadget_index);
        return true;
    }
    return false;
}

bool Runtime::answer_photo_action(const keys::ActionEvent& action) {
    const std::string_view id = action.action;
    if (!id.starts_with("photo."))
        return false;
    if (!photo_mode())
        return true;
    const bool pressed = action.phase == keys::Phase::pressed;
    const bool repeated = action.phase == keys::Phase::repeated && answers_repeat(id);
    if (!pressed && !repeated)
        return true;
    if (id == "photo.leave") {
        leave_photo_mode();
        return true;
    }
    if (id == "photo.capture") {
        // One place for Enter, Ctrl+F9 and any later button. A photo asked
        // for before a photo-mode frame has been presented waits there.
        take_photo();
        return true;
    }
    if (id == "photo.copy") {
        copy_last_photo();
        return true;
    }
    if (id == "photo.freeze") {
        // Freeze lets a frozen clock run again, as Hold picture lets go of
        // the picture, so the keys alone can get back to the match's speed.
        if (photo_time_is_local() || photo_time_is_replay()) {
            if (photo_frozen())
                std::ignore = photo_run();
            else
                std::ignore = photo_freeze();
        } else {
            std::ignore = photo_hold_picture();
        }
        return true;
    }
    if (id == "photo.step") {
        std::ignore = photo_step();
        return true;
    }
    if (id == "photo.step-back") {
        std::ignore = photo_step_back();
        return true;
    }
    // Ten seconds and one minute, the same steps as the playback bar.
    if (id == "photo.scrub-back") {
        std::ignore = photo_scrub(-300);
        return true;
    }
    if (id == "photo.scrub-forward") {
        std::ignore = photo_scrub(300);
        return true;
    }
    if (id == "photo.scrub-back-long") {
        std::ignore = photo_scrub(-1800);
        return true;
    }
    if (id == "photo.scrub-forward-long") {
        std::ignore = photo_scrub(1800);
        return true;
    }
    if (id == "photo.shutter-back" || id == "photo.shutter-on") {
        const int32_t now = photo_shutter_eighth();
        const int32_t next = id == "photo.shutter-on" ? std::min(now + 1, int32_t{8})
                                                      : std::max(now - 1, int32_t{0});
        std::ignore = photo_between(next);
        return true;
    }
    if (id == "photo.zoom-in" || id == "photo.zoom-out") {
        // The photo range, whether or not Mouse wheel zoom is on. A held
        // picture stays where it is. The key is taken either way.
        if (!photo_camera_locked()) {
            const float target = wheel_zoom_target(id == "photo.zoom-in" ? 1.0F : -1.0F);
            EngineSettingsState::ease_zoom_about_centre(*this, target);
        }
        return true;
    }
    if (id == "photo.panel") {
        toggle_photo_panel();
        return true;
    }
    if (id == "photo.mark") {
        // A held picture stays where it is. The key is taken either way.
        if (!photo_camera_locked())
            photo_mark_area();
        return true;
    }
    if (id == "photo.mark-left" || id == "photo.mark-right" || id == "photo.mark-up" ||
        id == "photo.mark-down") {
        if (!photo_camera_locked()) {
            const int across = id == "photo.mark-left" ? -1 : (id == "photo.mark-right" ? 1 : 0);
            const int down = id == "photo.mark-up" ? -1 : (id == "photo.mark-down" ? 1 : 0);
            photo_poster_grow(across, down);
        }
        return true;
    }
    if (id == "photo.guides") {
        cycle_photo_guides();
        return true;
    }
    if (id == "photo.turn-left" || id == "photo.turn-right" || id == "photo.tilt-up" ||
        id == "photo.tilt-down") {
        constexpr float kStep = 5.0F;
        bool turned = false;
        if (id == "photo.turn-left")
            turned = photo_turn(-kStep);
        else if (id == "photo.turn-right")
            turned = photo_turn(kStep);
        else if (id == "photo.tilt-up")
            turned = photo_tilt(kStep);
        else
            turned = photo_tilt(-kStep);
        if (!turned) {
            const std::string reason = photo_turn_reason();
            if (!reason.empty()) {
                status_ = reason;
                photo_notice_ = reason;
            }
        }
        return true;
    }
    return true;
}

std::vector<oa::ui::hud::PanelButton> Runtime::hud_focus_buttons() const {
    std::vector<oa::ui::hud::PanelButton> buttons;
    if (!match_hud_)
        return buttons;
    const auto& gadgets = match_hud_->layout.gadgets;
    buttons.resize(gadgets.size());
    for (std::size_t index = 0; index < gadgets.size(); ++index) {
        const auto& gadget = gadgets[index];
        oa::ui::hud::PanelButton& button = buttons[index];
        button.name = gadget.common.name.c_str();
        button.x = gadget.common.x;
        button.y = gadget.common.y;
        button.width = gadget.common.width;
        button.height = gadget.common.height;
        button.attributes = static_cast<uint8_t>(gadget.common.common_attributes);
        const auto* fields = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields);
        const bool state_gray = index < match_hud_states_.size() && match_hud_states_[index].grayed;
        button.grayed = state_gray || (fields != nullptr && fields->grayed_out);
        button.active = gadget.common.type == oa::ui::gui_layout::GadgetType::button &&
                        gadget.common.active != 0 && fields != nullptr;
    }
    return buttons;
}

void Runtime::toggle_hud_button_focus() {
    if (hud_buttons_focused_) {
        leave_hud_button_focus();
        return;
    }
    if (match_ == nullptr || match_finished_ || match_paused_ || photo_mode() || unit_info_panel_ ||
        !match_hud_)
        return;
    const std::vector<oa::ui::hud::PanelButton> buttons = hud_focus_buttons();
    const std::vector<int32_t> stops = oa::ui::hud::panel_button_stops(buttons);
    if (stops.empty())
        return;
    hud_buttons_focused_ = true;
    hud_button_focus_ = stops.front();
    if (oa_layer_ != nullptr && oa_layer_->always_show_focus())
        oa_layer_->note_family_tab();
}

void Runtime::leave_hud_button_focus() {
    if (!hud_buttons_focused_)
        return;
    hud_buttons_focused_ = false;
    hud_button_focus_ = -1;
    if (oa_layer_ != nullptr)
        oa_layer_->note_family_return();
}

bool Runtime::answer_hud_button_focus_key(const SDL_KeyboardEvent& key) {
    namespace hud = oa::ui::hud;
    namespace bindings = oa::ui::key_bindings;
    if (!hud_buttons_focused_ || match_ == nullptr || match_finished_ || match_paused_ ||
        photo_mode() || unit_info_panel_ || !match_hud_)
        return false;
    const bool modified = (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
    const bool tab_key = !modified && (key.key == SDLK_TAB || key.scancode == SDL_SCANCODE_TAB);
    const std::vector<hud::PanelButton> buttons = hud_focus_buttons();
    // A panel that shows no button any more (the selection went) ends the
    // focus, so the keys go back to the battlefield.
    if (hud::panel_button_stops(buttons).empty()) {
        leave_hud_button_focus();
        return false;
    }
    // In a shared game, and wherever the alliance menu is offered, Tab opens
    // that menu. It is not this mode's next key, even when next is also Tab.
    if (tab_key && (multiplayer_session() || team_menu_every_game())) {
        for (const bindings::ActionEvent& fed : match_action_events()) {
            if (fed.phase == bindings::Phase::pressed && fed.action == "game.team-menu")
                return false;
        }
    }
    // Next and Previous are the bound actions. The direction is the action's,
    // so a Previous chord with no Shift still goes backward.
    const bool next = fired_action("ui.menu-focus-next") != nullptr;
    const bool previous = fired_action("ui.menu-focus-previous") != nullptr;
    if (next || previous) {
        if (oa_layer_ != nullptr)
            oa_layer_->note_family_tab();
        const hud::PanelFocusStep step = hud::step_panel_button_focus(
            buttons,
            hud_button_focus_,
            previous && !next ? hud::PanelFocusMove::tab_previous : hud::PanelFocusMove::tab_next,
            true
        );
        if (step.index > 0)
            hud_button_focus_ = step.index;
        return true;
    }
    const bool ring = oa_layer_ != nullptr && oa_layer_->family_ring_shown();
    if (!ring)
        return false;
    const auto pressed = [](const bindings::ActionEvent* fired) {
        return fired != nullptr && fired->phase == bindings::Phase::pressed;
    };
    hud::PanelFocusMove move = hud::PanelFocusMove::press;
    bool arrow = false;
    if (fired_action("ui.menu-focus-left") != nullptr) {
        move = hud::PanelFocusMove::left;
        arrow = true;
    } else if (fired_action("ui.menu-focus-right") != nullptr) {
        move = hud::PanelFocusMove::right;
        arrow = true;
    } else if (
        fired_action("ui.menu-focus-up") != nullptr || fired_action("ui.menu-list-up") != nullptr
    ) {
        move = hud::PanelFocusMove::up;
        arrow = true;
    } else if (
        fired_action("ui.menu-focus-down") != nullptr ||
        fired_action("ui.menu-list-down") != nullptr
    ) {
        move = hud::PanelFocusMove::down;
        arrow = true;
    } else if (pressed(fired_action("ui.menu-cancel"))) {
        leave_hud_button_focus();
        return true;
    } else if (!pressed(fired_action("ui.menu-accept"))) {
        return false;
    }
    if (arrow) {
        const hud::PanelFocusStep step =
            hud::step_panel_button_focus(buttons, hud_button_focus_, move, true);
        if (step.index > 0)
            hud_button_focus_ = step.index;
        return true;
    }
    const hud::PanelFocusStep pressed_stop =
        hud::step_panel_button_focus(buttons, hud_button_focus_, hud::PanelFocusMove::press, true);
    if (pressed_stop.press && pressed_stop.index > 0)
        activate_match_hud(static_cast<std::size_t>(pressed_stop.index));
    if (oa_layer_ != nullptr)
        oa_layer_->note_family_return();
    return true;
}

bool Runtime::handle_match_action(const keys::ActionEvent& action) {
    // Action ids are strings, so this is a chain of comparisons.
    const std::string_view id = action.action;
    // Brain Lab's own keys answer only while a Brain Lab match plays, and
    // photo mode, which has its own step, leaves them be. Any other phase
    // is swallowed.
    if (id.starts_with("watch.lab-")) {
        const bool repeated = action.phase == keys::Phase::repeated && answers_repeat(id);
        if (!photo_mode() && (action.phase == keys::Phase::pressed || repeated))
            std::ignore = brain_lab_action(id);
        return true;
    }
    // A replay's own keys are taken before photo mode and before the match.
    // They answer only while a replay plays. Any other phase is swallowed.
    if (id.starts_with("watch.replay-") || id == "watch.next-player-view" ||
        id == "watch.previous-player-view" || id == "watch.whole-view" ||
        id == "watch.camera-mode") {
        // Photo mode has its own step and scrub. The bar's keys do nothing
        // here, including C, Q and the pinned bar.
        if (photo_mode())
            return true;
        if (action.phase == keys::Phase::pressed)
            static_cast<void>(replay_viewer_command(id));
        return true;
    }
    if (id == "game.photo-mode") {
        leave_hud_button_focus();
        if (!photo_mode() && action.phase == keys::Phase::pressed)
            std::ignore = enter_photo_mode();
        return true;
    }
    if (answer_photo_action(action))
        return true;
    // Anything photo mode does not name is taken and does nothing. The
    // game menu is named, and leaves before it opens.
    if (photo_mode() && !photo_match_command(id))
        return true;
    // The megamap's toggle on a chord that is no key, such as a turn of the
    // wheel (take_wheel_actions). A key is taken before it gets here
    // (take_megamap_toggle).
    if (id == "megamap.toggle") {
        if (!megamap_on())
            return false;
        if (action.phase == keys::Phase::pressed)
            set_megamap_open(!megamap_open_);
        return true;
    }
    if (id == "game.kill-board" || id == "game.resource-panel") {
        if ((current_extension_state() & extension_state::replay) != 0) {
            if (action.phase == keys::Phase::pressed)
                replay_toggle_stats_panel();
            return true;
        }
        if (resource_panel_f4_key())
            return true;
        if (match_console() == nullptr)
            return false;
        run_console_hotkey(oa::ui::console::hotkey::f1 + 3);
        return true;
    }
    if (id == "game.pin-unit") {
        auto& game = match_->state().game;
        game.pinned_unit_a_valid = game.cursor_unit_id != 0 ? 1U : 0U;
        if (game.cursor_unit_id != 0)
            game.pinned_unit_a = game.cursor_unit_id;
        return true;
    }
    if (id == "game.unit-info") {
        // Without a unit to show, F1 does nothing.
        std::ignore = open_unit_info();
        return true;
    }
    if (id == "ui.hud-focus") {
        if (action.phase == keys::Phase::pressed)
            toggle_hud_button_focus();
        return true;
    }
    if (id == "game.menu") {
        // The game menu is the match's own. Photo mode ends first, so the
        // menu opens on the interface the player left.
        if (photo_mode())
            leave_photo_mode();
        // A silent player's window stands until they are back or rejected.
        if (silent_player_shown())
            return true;
        if (match_paused_)
            resume_match_pause();
        else
            show_match_pause_menu();
        return true;
    }
    if (id == "camera.next-report") {
        oa::sim::messages::cycle_reported_units(match_->state(), message_hooks());
        return true;
    }
    if (id == "game.clear-messages") {
        oa::sim::messages::clear_messages(match_->state().game);
        return true;
    }
    // Pause flips the pause bit and opens no menu; a finished match keeps it
    // as it is. Pause is a console hotkey and a match is running, so it is
    // always taken. Pressed while the pause the window's absence holds has
    // yet to end, it keeps the match paused, now as the player's own pause.
    if (id == "game.pause") {
        // A replay's pause is the playback's. The bit alone is dropped by a jump.
        if (photo_mode() && photo_time_is_replay()) {
            if (action.phase == keys::Phase::pressed) {
                if (photo_frozen())
                    std::ignore = photo_run();
                else
                    std::ignore = photo_freeze();
            }
            return true;
        }
        if (away_pause_holds()) {
            away_pause_.held = false;
            away_pause_.resume_ns.reset();
        } else if (!match_finished_)
            run_console_hotkey(oa::ui::console::hotkey::pause);
        return true;
    }
    if (id == "game.screenshot") {
        capture_screenshot();
        return true;
    }
    // The chat line stays open under a silent player's window, which takes
    // line after line.
    if (id == "chat.cancel") {
        if (!silent_player_shown())
            close_chat_line();
        return true;
    }
    if (id == "chat.send") {
        submit_chat_line();
        if (silent_player_shown())
            open_chat_line();
        return true;
    }
    // Escape takes back an armed command and keeps the selection; with none
    // armed it drops the selection. With the Escape opens the game menu
    // setting on and nothing selected, it opens the in-game menu as F2 does,
    // which does not stop a shared game; with the menu open, the event
    // handler closes it.
    if (id == "game.back") {
        if (match_paused_)
            return false;
        if (match_command_ != MatchCommand::none || pending_build_type_ != 0) {
            cancel_match_order();
            return true;
        }
        if (!match_finished_ && !has_local_selection() &&
            EngineSettingsState::escape_opens_menu(*this)) {
            show_match_pause_menu();
            return true;
        }
        clear_match_selection();
        return true;
    }
    if (id == "order.self-destruct") {
        if (selected_match_unit_ == 0)
            return false;
        // A countdown already running stops at once. Starting one holds when
        // Hold to confirm is on.
        if (start_self_destruct_hold(hold_key_scancode_, false, 0, 0))
            return true;
        const std::vector<uint16_t> ids = selected_local_ids();
        match_->toggle_self_destruct(ids);
        status_ = "Self-destruct";
        return true;
    }
    if (const int assigned = action_number(id, "group.assign-"); assigned != 0) {
        assign_squad(assigned);
        return true;
    }
    if (const int selected = action_number(id, "group.select-"); selected != 0) {
        select_squad(selected, false, group_key_view_move(selected));
        return true;
    }
    if (const int added = action_number(id, "group.add-"); added != 0) {
        select_squad(added, true, group_key_view_move(added));
        return true;
    }
    if (const int page = action_number(id, "build.page-"); page != 0) {
        show_match_page_by_key(page - 1);
        return true;
    }
    // The five damage-bar keys all toggle the bars. With Select groups
    // without Alt, Shift+1, Shift+3 and Shift+8 are group adds by the key
    // resolution, so this handler never sees those chords then.
    if (id == "game.health-bars") {
        run_console_hotkey(static_cast<uint32_t>('`'));
        return true;
    }
    if (id == "game.health-bars-mode-1") {
        run_console_hotkey(static_cast<uint32_t>('!'));
        return true;
    }
    if (id == "game.health-bars-mode-2") {
        run_console_hotkey(static_cast<uint32_t>('#'));
        return true;
    }
    if (id == "game.health-bars-mode-3") {
        run_console_hotkey(static_cast<uint32_t>('*'));
        return true;
    }
    if (id == "game.health-bars-mode-4") {
        run_console_hotkey(static_cast<uint32_t>('~'));
        return true;
    }
    if (const int stored = action_number(id, "camera.bookmark-set-"); stored >= 1 && stored <= 4) {
        run_console_hotkey(oa::ui::console::hotkey::control_f5 + static_cast<uint32_t>(stored - 1));
        return true;
    }
    if (const int recalled = action_number(id, "camera.bookmark-go-");
        recalled >= 1 && recalled <= 4) {
        run_console_hotkey(oa::ui::console::hotkey::f5 + static_cast<uint32_t>(recalled - 1));
        return true;
    }
    if (id == "select.all") {
        // Ctrl+A selects every unit of the player's that can be selected, as
        // 3.1c does: a place in the player's unit list that holds no unit stays
        // as it is. The panel shows the first of them, as before.
        auto& world = match_->state();
        world.game.local_player_index = match_local_player_;
        oa::sim::selection::select_all(world, selection_hooks());
        selected_match_unit_ = 0;
        adopt_selected_units();
        int count = 0;
        for (const auto& slot : match_->world().slots)
            count += slot.unit != nullptr && slot.owner_index == match_local_player_ &&
                     (slot.unit->flags & OA_UNIT_FLAG_SELECTED) != 0;
        status_ = count == 0 ? "No units" : std::to_string(count) + " selected";
        return true;
    }
    if (id == "select.commander") {
        select_and_follow_commander(false);
        return true;
    }
    if (id == "select.commander-add") {
        select_and_follow_commander(true);
        return true;
    }
    if (id == "select.idle-builders") {
        const bool shift = (input_modifiers(ModifierUse::keyboard) & SDL_KMOD_SHIFT) != 0;
        if (selection_shortcut_key(SelectionShortcut::idle_builders, shift))
            return true;
        select_builders_by_movement(true);
        return true;
    }
    if (id == "select.idle-factories") {
        const bool shift = (input_modifiers(ModifierUse::keyboard) & SDL_KMOD_SHIFT) != 0;
        if (selection_shortcut_key(SelectionShortcut::idle_factories, shift))
            return true;
        select_builders_by_movement(false);
        return true;
    }
    if (id == "select.builders" || id == "select.factories" || id == "select.aircraft") {
        const bool shift = (input_modifiers(ModifierUse::keyboard) & SDL_KMOD_SHIFT) != 0;
        const char* tag = "CTRL_V";
        if (id == "select.builders")
            tag = "CTRL_B";
        else if (id == "select.factories")
            tag = "CTRL_F";
        select_by_tag(tag, shift, TagReach::map);
        return true;
    }
    constexpr std::string_view category = "select.category-";
    if (id.starts_with(category) && id.size() == category.size() + 1) {
        const char letter = id.back();
        if (letter >= 'a' && letter <= 'z') {
            const bool shift = (input_modifiers(ModifierUse::keyboard) & SDL_KMOD_SHIFT) != 0;
            std::string word = "CTRL_";
            word.push_back(static_cast<char>(letter - 'a' + 'A'));
            select_by_tag(word, shift, TagReach::map);
            return true;
        }
    }
    constexpr std::string_view tag_action = "select.tag-";
    if (id.starts_with(tag_action)) {
        const bool shift = (input_modifiers(ModifierUse::keyboard) & SDL_KMOD_SHIFT) != 0;
        for (const GatheredTag& tag : gathered_tags_) {
            if (tag.action != id)
                continue;
            select_by_tag(tag.word, shift, TagReach::two_press);
            return true;
        }
        return true;
    }
    if (id == "select.on-screen" || id == "select.armed-on-screen") {
        const bool shift = (input_modifiers(ModifierUse::keyboard) & SDL_KMOD_SHIFT) != 0;
        if (selection_shortcut_key(SelectionShortcut::on_screen, shift))
            return true;
        // Ctrl+S selects the local units of the on-screen list: those whose
        // box overlaps the view.
        auto& world = match_->state();
        world.game.local_player_index = match_local_player_;
        oa::sim::selection::select_visible_units(world, on_screen_lists(), selection_hooks());
        adopt_selected_units();
        return true;
    }
    if (id == "select.same-type") {
        // Ctrl+Z adds to the selection every selectable local unit, anywhere
        // on the map, whose type is the type of any selected unit, as 3.1c
        // does. The type set holds the profile's type ids, or every type id
        // with ui.selection-shortcuts' same-type-bitset-fix.
        auto& world = match_->state();
        world.game.local_player_index = match_local_player_;
        const bool every_type =
            selection_shortcuts_on() && ui_rules().selection_shortcuts.same_type_bitset_fix;
        oa::sim::selection::select_matching_types(
            world,
            selection_hooks(),
            every_type ? oa::data::limits::highest_type_bits : limits_.unit_types.bitset_bits
        );
        adopt_selected_units();
        int count = 0;
        for (const auto& slot : match_->world().slots)
            count += slot.unit != nullptr && slot.owner_index == match_local_player_ &&
                     (slot.unit->flags & OA_UNIT_FLAG_SELECTED) != 0;
        status_ = count == 0 ? "No units" : std::to_string(count) + " selected";
        return true;
    }
    if (id == "select.next-primary" || id == "select.previous-primary") {
        if (selected_match_unit_ == 0)
            return false;
        cycle_selected_primary(id == "select.previous-primary");
        return true;
    }
    if (id == "camera.follow" || id == "camera.follow-previous") {
        // A held picture is not followed. The key is taken.
        if (photo_camera_locked())
            return true;
        cycle_match_tracking(id == "camera.follow-previous");
        return true;
    }
    // Space shows the status strip and the kills board only while it is
    // held (draw_status_panel, draw_match_kill_board), as 3.1c does: its
    // press selects nothing and moves no camera.
    if (id == "game.status-strip")
        return true;
    // Home centres the view on the selected unit, or with none selects the
    // local commander and centres on it. In photo mode it centres on the
    // commander and selects nothing.
    if (id == "camera.centre") {
        // A held picture is not centred. The key is taken.
        if (photo_camera_locked())
            return true;
        if (selected_match_unit_ != 0) {
            center_camera_on_unit(selected_match_unit_);
        } else if (photo_mode()) {
            for (const auto& slot : match_->world().slots) {
                if (slot.unit_index == 0 || slot.unit == nullptr ||
                    slot.owner_index != match_local_player_ || slot.unit->type_index == 0)
                    continue;
                center_camera_on_unit(slot.unit_index);
                break;
            }
        } else {
            select_local_commander();
            apply_match_hud_for_selection();
            if (selected_match_unit_ != 0)
                center_camera_on_unit(selected_match_unit_);
        }
        status_ = "Center";
        return true;
    }
    // H opens SHARE in a shared game and is taken in every game.
    if (id == "game.share-panel") {
        run_console_hotkey(static_cast<uint32_t>('h'));
        return true;
    }
    // 'n' centres the view on the next local unit not yet visited and marks
    // the local units then on screen visited; it selects nothing.
    if (id == "camera.next-unit") {
        auto& world = match_->state();
        world.game.local_player_index = match_local_player_;
        oa::sim::selection::cycle_next_unit(world, on_screen_lists(), selection_hooks());
        if (const auto next = world.game.cycle_unit_id; next != 0)
            status_ = "Next " + unit_info_name(next);
        return true;
    }
    // A multiplayer game's watcher changes no speed.
    if (id == "game.speed-up" || id == "game.speed-down") {
        if (action.phase != keys::Phase::pressed && action.phase != keys::Phase::repeated)
            return false;
        // Photo mode drives its own slow motion on a match on this machine.
        // A replay keeps the speed it is watched at. A shared match is taken
        // and does not change anyone's speed.
        if (photo_mode()) {
            if (photo_time_is_replay()) {
                call_hook_or_report<&Extension::replay_step_speed>(
                    extension_, hook_error_report(), *this, id == "game.speed-up" ? 1 : -1
                );
                note_replay_photo_pace();
            } else if (photo_time_is_local()) {
                // Frozen, Slow 1 to the fastest slow speed, then the match's
                // own speed: + climbs that ladder and - goes down it.
                const int32_t now = photo_slow_speed();
                if (id == "game.speed-up") {
                    if (photo_frozen())
                        std::ignore = photo_slow(1);
                    else if (now != 0 && !photo_slow(now + 1))
                        std::ignore = photo_run();
                } else if (now == 0 && !photo_frozen()) {
                    std::ignore = photo_slow(9);
                } else if (now == 1) {
                    std::ignore = photo_freeze();
                } else if (now > 1) {
                    std::ignore = photo_slow(now - 1);
                }
            }
            return true;
        }
        // A replay's + and - step the speed it is watched at. A recording's own speed change
        // still paces it, and does not put the viewer's speed back.
        if ((current_extension_state() & extension_state::replay) != 0)
            call_hook_or_report<&Extension::replay_step_speed>(
                extension_, hook_error_report(), *this, id == "game.speed-up" ? 1 : -1
            );
        else if ((current_extension_state() & extension_state::local_watcher) == 0)
            adjust_game_speed(id == "game.speed-up" ? 1 : -1);
        return true;
    }
    // The page keys take the order page into their turn, and sound whether
    // or not a page turns; each repeat of a held one turns again.
    if (id == "build.page-next" || id == "build.page-previous") {
        if (action.phase != keys::Phase::pressed && action.phase != keys::Phase::repeated)
            return false;
        play_match_interface_sound("nextbuildmenu");
        press_match_panel_page(
            id == "build.page-next" ? oa::ui::hud::BuildPanelClick::page_forward
                                    : oa::ui::hud::BuildPanelClick::page_back,
            true
        );
        return true;
    }
    if (id == "chat.open") {
        open_chat_line();
        return true;
    }
    if (id == "camera.classic-view" || id == "camera.unlocked")
        return answer_live_view_key(id);
    if (id == "camera.zoom-in-key" || id == "camera.zoom-out-key" || id == "camera.zoom-reset")
        return zoom_match_from_key(id);
    if (id == "chat.open-allies") {
        open_allies_chat_line();
        return true;
    }
    // Cancel takes back only an armed order or a placement. Clear drops only
    // the selection, and leaves an armed order armed.
    if (id == "order.cancel") {
        cancel_match_order();
        return true;
    }
    if (id == "select.clear") {
        clear_match_selection();
        return true;
    }
    if (const int cell = build_cell_number(id); cell != 0) {
        // Past the last shown build button, and on the orders page, the key
        // is taken and nothing is pressed: no page turns and no order arms.
        std::ignore = press_build_cell(cell);
        return true;
    }
    return press_shown_panel_action(id, action.phase);
}

bool Runtime::handle_match_hotkey(const SDL_KeyboardEvent& key) {
    if (screen_ != Screen::match || !match_)
        return false;
    hold_key_scancode_ = static_cast<uint16_t>(key.scancode);
    // Escape ends a hold and still does what it was going to do.
    if (key.key == SDLK_ESCAPE && !key.repeat)
        cancel_hold_confirm();
    // dispatch_event feeds a key before the screen sees it. A check, and any
    // other caller, hands the key here directly. The down flag is the key's
    // own state, including a held key's repeat, so it does not say whether
    // the dispatcher has seen this press. Feeding a press that was already
    // given is a second down with no up, which lets a latch go and drops a
    // sticky modifier before this handler reads the action.
    if (!match_key_already_fed_) {
        SDL_Event fed_event{};
        fed_event.key = key;
        fed_event.type = SDL_EVENT_KEY_DOWN;
        fed_event.key.down = true;
        feed_input_actions(fed_event);
    }
    // The surrender confirmation takes the keys ahead of the chat line and
    // a marker's text, which keep what was typed for after it.
    const bool question = match_question_open();
    // A held key's repeats press no hotkey but the speed keys, the page
    // keys and the zoom keys: held '+' or '-' goes on changing the game speed,
    // a step with each repeat, as in 3.1c, and stops at the fastest or the
    // slowest; held ',' or '.' goes on turning the order panel's page, a page
    // and a nextbuildmenu with each repeat, as in 3.1c, taking the order page
    // into its turn as a press does; held zoom-in or zoom-out takes another
    // wheel step about the battlefield's centre. Held Backspace goes on
    // deleting from the chat line or a marker's text being typed, as held
    // keys go on typing in 3.1c; held letters arrive as repeated text.
    const bool deletes_typed_text =
        !question && key.key == SDLK_BACKSPACE && (chat_composing_ || whiteboard_input_.editing);
    const auto events = match_action_events();
    // Another key's press ends a run of presses of one group's key. A
    // modifier's own key does not: Alt may go down again between the two.
    if (!key.repeat && !modifier_key(key.scancode) && !group_key_pressed(events))
        group_key_last_ = 0;
    // Photo mode answers only the commands photo_match_command names. The
    // rest, including the chat line, the kills board and the console, are
    // taken here so they do not reach the match. Pan stays a held key.
    if (photo_mode()) {
        // A photo command wins over a match command on the same chord, so
        // Ctrl+F9 takes a photo here and a screenshot outside photo mode.
        for (const keys::ActionEvent& fed : events) {
            if (!fed.action.starts_with("photo."))
                continue;
            const bool answers = fed.phase == keys::Phase::pressed ||
                                 (fed.phase == keys::Phase::repeated && answers_repeat(fed.action));
            if (answers && handle_match_action(fed))
                return true;
        }
        for (const keys::ActionEvent& fed : events) {
            if (fed.action.starts_with("photo."))
                continue;
            const bool answers = fed.phase == keys::Phase::pressed ||
                                 (fed.phase == keys::Phase::repeated && answers_repeat(fed.action));
            if (answers && handle_match_action(fed))
                return true;
        }
        return true;
    }
    if (key.repeat && !deletes_typed_text && !repeats_speed_or_page(events))
        return false;
    if ((!question && take_whiteboard_chord(key)) || take_megamap_toggle(key))
        return true;
    if (const keys::ActionEvent* pressed = find_pressed(
            events,
            {"game.kill-board",
             "game.resource-panel",
             "game.unit-info",
             "game.pin-unit",
             "game.menu",
             "camera.next-report",
             "game.clear-messages",
             "game.pause",
             "game.screenshot"}
        ))
        return handle_match_action(*pressed);
    if (chat_composing_ && !question) {
        if (const keys::ActionEvent* cancel = find_pressed(events, {"chat.cancel"}))
            return handle_match_action(*cancel);
        if (const keys::ActionEvent* send = find_pressed(events, {"chat.send"}))
            return handle_match_action(*send);
        // chat.cancel is fixed to Escape, so Ctrl+Escape emits nothing while
        // the line is open. The key still closes it.
        if (key.key == SDLK_ESCAPE) {
            if (!silent_player_shown())
                close_chat_line();
            return true;
        }
        if (key.key == SDLK_BACKSPACE && !chat_buffer_.empty()) {
            // The line is typed text: the key takes the whole last character.
            chat_buffer_.erase(oa::present::last_character_start(chat_buffer_));
            return true;
        }
        return true;
    }
    // The surrender confirmation answers its accept action: Yes when a close
    // request asked it, else No, its Enter default. escape_match_menu answers
    // its cancel action.
    const auto* menu_accept = fired_action("ui.menu-accept");
    const bool menu_accept_down =
        menu_accept != nullptr && menu_accept->phase == keys::Phase::pressed;
    if (match_paused_ && menu_accept_down && enter_match_menu())
        return true;
    // The unit info panel's accept and cancel actions are both DONE, and so
    // is that button's gui action. Space is the panel's.
    if (unit_info_panel_) {
        const std::string done_action = gui_action_id("UNITINFOx", kUnitInfoDone);
        bool done_pressed = false;
        for (const keys::ActionEvent& fed : events) {
            if (fed.phase == keys::Phase::pressed && fed.action == done_action)
                done_pressed = true;
        }
        const auto* menu_cancel = fired_action("ui.menu-cancel");
        const bool menu_cancel_down =
            menu_cancel != nullptr && menu_cancel->phase == keys::Phase::pressed;
        if (menu_accept_down || menu_cancel_down || done_pressed) {
            press_unit_info_done();
            return true;
        }
    }
    // The in-game menu's and the tab menu's panels, and the preferences a
    // match opens, take the keys they answer while they hold the keyboard.
    if (press_match_panel_key(key))
        return true;
    // Focus of the order buttons and the build page takes the menu's next and
    // previous actions, and, once the ring shows, its arrows, Return and
    // Escape. While the ring is hidden the other keys go on to the match.
    if (answer_hud_button_focus_key(key))
        return true;
    // The console's actions come before Escape and the play keys, so a shared
    // game's Tab opens the allies menu and, with the debug keys on, '=', ']',
    // I and M do not change the speed, press a quick key or arm Move.
    if (const keys::ActionEvent* console_press = find_console_press(events)) {
        if (match_console() != nullptr) {
            const std::optional<uint32_t> hotkey = console_code(console_press->action);
            if (hotkey) {
                run_console_hotkey(*hotkey);
                return true;
            }
        }
    }
    if (const keys::ActionEvent* back = find_pressed(events, {"game.back"}))
        return handle_match_action(*back);
    if (match_paused_)
        return false;
    // A replay's view and camera keys win over a match key on the same
    // letter, and so do a Brain Lab match's.
    if ((current_extension_state() & extension_state::replay) != 0 || brain_lab_running()) {
        for (const keys::ActionEvent& fed : events) {
            if (fed.phase != keys::Phase::pressed)
                continue;
            const std::string_view watch_id = fed.action;
            if (watch_id != "watch.next-player-view" && watch_id != "watch.previous-player-view" &&
                watch_id != "watch.whole-view" && watch_id != "watch.camera-mode")
                continue;
            return handle_match_action(fed);
        }
    }
    for (const keys::ActionEvent& fed : events) {
        const bool answers = fed.phase == keys::Phase::pressed ||
                             (fed.phase == keys::Phase::repeated && answers_repeat(fed.action));
        if (!answers)
            continue;
        if (handle_match_action(fed))
            return true;
    }
    return false;
}

void Runtime::cancel_match_order() {
    if (!match_)
        return;
    if (match_command_ == MatchCommand::none && pending_build_type_ == 0)
        return;
    reset_match_command();
    pending_build_type_ = 0;
    oa::sim::gameplay_input::set_pointer_command(
        match_->state().game, oa::sim::gameplay_input::OrderCommand::default_order
    );
    apply_match_hud_for_selection();
    status_ = "Command cancelled";
}

void Runtime::clear_match_selection() {
    if (!match_)
        return;
    // The unit info panel over the order panel closes with the selection,
    // as a click that drops it closes it. An armed order stays armed.
    clear_local_selection();
    close_unit_info();
    apply_match_hud_for_selection();
    status_ = "Selection cleared";
}

void Runtime::cancel_or_clear_match_command() {
    if (!match_)
        return;
    if (match_command_ != MatchCommand::none || pending_build_type_ != 0)
        cancel_match_order();
    else
        clear_match_selection();
}

bool Runtime::press_build_cell(int cell) {
    if (cell < 1 || cell > 12 || !match_hud_ || unit_info_panel_)
        return false;
    const std::vector<std::size_t> cells = build_cell_gadgets();
    if (static_cast<std::size_t>(cell) > cells.size())
        return false;
    activate_match_hud(cells[static_cast<std::size_t>(cell - 1)], true);
    return true;
}

void Runtime::select_match_unit(float x, float y, int32_t clicks) {
    if (!match_ || brain_lab_running())
        return;
    update_pointer(x, y);
    auto& world = match_->state();
    world.game.local_player_index = match_local_player_;
    const auto id = hovered_match_unit_;
    const bool toggle = (input_modifiers(ModifierUse::selection) & SDL_KMOD_SHIFT) != 0;
    // The unit under the cursor, when it is a selectable local unit, is
    // selected in place of the others, or toggled with shift; the local
    // units on screen are then visited for 'n'.
    oa::sim::selection::select_cursor_unit(world, on_screen_lists(), toggle, selection_hooks());
    const auto* unit = id != 0 ? oa::world_unit_at(&world, id) : nullptr;
    if (unit == nullptr || (unit->flags & OA_UNIT_FLAG_SELECTED) == 0) {
        adopt_selected_units();
        return;
    }
    int count = 1;
    if (!toggle && clicks >= 2) {
        // Double-click selects, in Settings › Controls, says which units of
        // the type join it: those on screen, or those on the whole map, as
        // 3.1c's double-click selects them.
        const bool on_screen = engine_settings().double_click_selects ==
                               oa::ui::engine_settings::DoubleClickSelects::on_screen;
        const auto lists = on_screen_lists();
        const auto type = unit->type_index;
        for (auto& slot : match_->world().slots) {
            if (slot.unit_index == 0 || slot.unit == nullptr || slot.unit_index == id ||
                slot.owner_index != match_local_player_ || slot.unit->type_index != type ||
                !match_->selectable(slot.unit_index) ||
                (on_screen && !oa::sim::selection::unit_listed(world, lists, slot.unit_index)))
                continue;
            slot.unit->flags |= OA_UNIT_FLAG_SELECTED;
            ++count;
        }
    }
    if (!toggle)
        selected_match_unit_ = id;
    adopt_selected_units();
    const auto maximum = match_->world().slots[id].unit->type
                             ? match_->world().slots[id].unit->type->maximum_health
                             : 0;
    status_ = count > 1 ? std::to_string(count) + " " + unit_info_name(id)
                        : unit_info_name(id) + " " +
                              std::to_string(match_->world().slots[id].unit->health) + "/" +
                              std::to_string(maximum);
}

void Runtime::adopt_selected_units() {
    if (!match_)
        return;
    uint16_t first = 0;
    bool primary_kept = false;
    for (auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr ||
            slot.owner_index != match_local_player_ ||
            (slot.unit->flags & OA_UNIT_FLAG_SELECTED) == 0)
            continue;
        offline_services_.refresh_selected_unit(slot);
        if (first == 0)
            first = slot.unit_index;
        if (slot.unit_index == selected_match_unit_)
            primary_kept = true;
    }
    if (!primary_kept)
        selected_match_unit_ = first;
    apply_match_hud_for_selection();
}

void Runtime::box_select_units(int x0, int y0, int x1, int y1, bool add) {
    // No seat of a Brain Lab match is the person's.
    if (!match_ || brain_lab_running())
        return;
    auto& world = match_->state();
    world.game.local_player_index = match_local_player_;
    if (!add)
        selected_match_unit_ = 0;
    bool any = false;
    if (live_renderer_active()) {
        // The rotated view tests a unit where it drew it: the middle of its
        // drawn bounds in the box. The selection, its speech or sound and
        // the select-next marks follow as a classic box's do.
        struct Box {
            const Runtime* runtime;
            int left;
            int top;
            int right;
            int bottom;
        };

        Box box{this, std::min(x0, x1), std::min(y0, y1), std::max(x0, x1), std::max(y0, y1)};
        any = oa::sim::selection::select_units_where(
            world,
            on_screen_lists(),
            add,
            selection_hooks(),
            [](void* context, const oa::Unit& unit) {
                const auto& in = *static_cast<const Box*>(context);
                const auto bounds = in.runtime->live_unit_bounds(unit.id);
                if (!bounds)
                    return false;
                const auto centre_x = bounds->x1 + (bounds->x2 - bounds->x1) / 2;
                const auto centre_y = bounds->y1 + (bounds->y2 - bounds->y1) / 2;
                return centre_x >= in.left && centre_x <= in.right && centre_y >= in.top &&
                       centre_y <= in.bottom;
            },
            &box
        );
    } else {
        any = select_units_in_classic_box(x0, y0, x1, y1, add);
    }
    selection_shortcut_drag_filter();
    adopt_selected_units();
    int count = 0;
    for (const auto& slot : match_->world().slots)
        if (slot.unit != nullptr && slot.owner_index == match_local_player_ &&
            (slot.unit->flags & OA_UNIT_FLAG_SELECTED) != 0)
            ++count;
    // A box that leaves nothing selected drops the selection as a click
    // does, and the unit info panel over the order panel closes with it, as
    // in 3.1c.
    if (count == 0)
        close_unit_info();
    status_ = !any ? "No units" : std::to_string(count) + " selected";
}

bool Runtime::select_units_in_classic_box(int x0, int y0, int x1, int y1, bool add) {
    auto& world = match_->state();
    // The corners are the drag's ends on the canvas, projected from the
    // camera the view has now; the box goes back to Game.drag_start and
    // drag_end as map points at height 0.
    const auto zoom = match_zoom() == 0.0F ? 1.0 : static_cast<double>(match_zoom());
    const auto map_point = [&](int x, int y) {
        return std::array<int32_t, 3>{
            match_camera_x_ + static_cast<int32_t>(
                                  std::llround(static_cast<double>(x - match_layout_.left) / zoom)
                              ),
            0,
            match_camera_z_ + static_cast<int32_t>(
                                  std::llround(static_cast<double>(y - match_layout_.top) / zoom)
                              )
        };
    };
    const auto start = map_point(x0, y0);
    const auto end = map_point(x1, y1);
    static_assert(sizeof start == sizeof world.game.drag_start);
    static_assert(sizeof end == sizeof world.game.drag_end);
    std::memcpy(world.game.drag_start, start.data(), sizeof world.game.drag_start);
    std::memcpy(world.game.drag_end, end.data(), sizeof world.game.drag_end);
    return oa::sim::selection::select_units_in_box(
        world, on_screen_lists(), add, selection_hooks()
    );
}

void Runtime::area_order_units(int x0, int y0, int x1, int y1, std::string_view kind) {
    if (!match_)
        return;
    if (x0 > x1)
        std::swap(x0, x1);
    if (y0 > y1)
        std::swap(y0, y1);
    const auto viewport = live_viewport(match_camera_x_, match_camera_z_);
    int count = 0;
    // Each selected unit takes the box's first order in place of its orders
    // (or after them, with shift held) and queues the rest behind it.
    std::vector<uint16_t> ordered;
    for (auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr || !match_->selectable(slot.unit_index))
            continue;
        const bool enemy = slot.owner_index != match_local_player_;
        const bool local = slot.owner_index == match_local_player_;
        if (kind == "attack" && !enemy)
            continue;
        if (kind == "repair" && !local)
            continue;
        if (live_renderer_active()) {
            // The rotated view tests a unit where it drew it, as its box
            // selection does.
            const auto bounds = live_unit_bounds(slot.unit_index);
            if (!bounds)
                continue;
            const auto centre_x = bounds->x1 + (bounds->x2 - bounds->x1) / 2;
            const auto centre_y = bounds->y1 + (bounds->y2 - bounds->y1) / 2;
            if (centre_x < x0 || centre_x > x1 || centre_y < y0 || centre_y > y1)
                continue;
        } else {
            // A unit of another machine's player is tested where the frame last
            // drawn showed it, on its playout, as the pointer picks it.
            auto screen = project_match_point(viewport, slot.unit->position);
            if (const MatchModels* models = drawn_match_models(); models != nullptr) {
                if (const auto pose = mirrored_pose(
                        *models, match_->state(), slot.unit_index, models->presentation.drawn_moment
                    ))
                    screen = project_match_point(
                        viewport,
                        {static_cast<uint32_t>(pose->position.x),
                         static_cast<uint32_t>(pose->position.y),
                         static_cast<uint32_t>(pose->position.z)}
                    );
            }
            if (screen.x < x0 || screen.x > x1 || screen.y < y0 || screen.y > y1)
                continue;
        }
        for_each_selected([&](uint16_t source) {
            if (source == slot.unit_index)
                return;
            const bool queue =
                queueing() || std::find(ordered.begin(), ordered.end(), source) != ordered.end();
            bool issued = true;
            try {
                if (kind == "attack")
                    issued = match_->issue_attack_command(source, slot.unit_index, queue, nullptr);
                else if (kind == "reclaim")
                    match_->issue_reclaim(source, slot.unit_index, queue);
                else if (kind == "repair")
                    issue_resume_or_repair_from(source, slot.unit_index, queue);
                else
                    issued = false;
            } catch (const std::exception&) {
                issued = false;
            }
            if (issued && !queue)
                ordered.push_back(source);
        });
        ++count;
    }
    finish_issued_command();
    status_ = std::string(kind) + " " + std::to_string(count);
}

oa::sim::speed::Range Runtime::game_speed_range() const {
    if (!match_)
        return {};
    auto range = oa::sim::speed::range_of(match_->rules().console.game_speed_range);
    if (game_speed_lock_)
        range = oa::sim::speed::locked(
            range,
            game_speed_lock_->slowest - oa::sim::speed::lock_offset,
            game_speed_lock_->fastest - oa::sim::speed::lock_offset
        );
    return range;
}

void Runtime::lock_game_speed(oa::sim::speed::Range lock) {
    game_speed_lock_ = lock;
}

void Runtime::unlock_game_speed() {
    game_speed_lock_.reset();
}

void Runtime::read_speed_lock_line(const char* text) {
    if (!match_ || (current_extension_state() & extension_state::multiplayer) != 0)
        return;
    const auto& rule = match_->rules().console.game_speed_range;
    if (!rule.enabled || !rule.syncon)
        return;
    const auto line = oa::sim::speed::read_lock_line(text);
    switch (line.request) {
    case oa::sim::speed::LockRequest::lock: {
        game_speed_lock_ =
            oa::sim::speed::locked(oa::sim::speed::range_of(rule), line.low, line.high);
        auto& world = match_->state();
        const auto range = game_speed_range();
        const int32_t speed = world.game.requested_speed;
        if (speed >= range.slowest && speed <= range.fastest)
            break;
        std::ignore = oa::sim::speed::set_speed(world, speed, message_hooks(), range);
        match_timing_.requested_rate = world.game.requested_speed;
        match_timing_.actual_rate = world.game.current_speed;
        preferences_.current_game_speed = world.game.current_speed;
        break;
    }
    case oa::sim::speed::LockRequest::unlock:
        game_speed_lock_.reset();
        break;
    case oa::sim::speed::LockRequest::none:
        break;
    }
}

void Runtime::adjust_game_speed(int delta) {
    auto& world = match_->state();
    const auto hooks = message_hooks();
    const auto range = game_speed_range();
    // '+' sets the speed only below the fastest, '-' only above the slowest.
    const int32_t before = world.game.requested_speed;
    const bool sets = delta > 0   ? before < range.fastest
                      : delta < 0 ? before > range.slowest
                                  : false;
    if (delta > 0)
        oa::sim::speed::raise_speed(world, hooks, range);
    else if (delta < 0)
        oa::sim::speed::lower_speed(world, hooks, range);
    match_timing_.requested_rate = world.game.requested_speed;
    match_timing_.actual_rate = world.game.current_speed;
    preferences_.current_game_speed = world.game.current_speed;
    if (sets)
        call_hook_or_report<&Extension::speed_changed>(
            extension_, hook_error_report(), *this, world.game.requested_speed
        );
}

bool Runtime::open_unit_info() {
    namespace hud = oa::ui::hud;
    if (!match_)
        return false;
    auto& world = match_->state();
    if ((world.game.frame_flags & hud::kFrameUnitInfoOpen) != 0)
        return false;
    const auto type = hud::unit_info_subject(
        world,
        hovered_gadget_name(),
        [](void* user, const char* name) -> uint16_t {
            return oa::sim::unit_spawn::find_type_index(
                static_cast<Runtime*>(user)->spawn_type_names_, name
            );
        },
        [](void* user, const oa::Player& viewer, const oa::Unit& unit) {
            try {
                return static_cast<Runtime*>(user)->match_->unit_shown(viewer.index, unit.id);
            } catch (const std::exception&) {
                return false;
            }
        },
        this
    );
    if (type == 0)
        return false;
    hud::PanelLoader loader{};
    loader.user = this;
    loader.load = [](void* user, const char* name, const oa::Unit*, int32_t) {
        auto& self = *static_cast<Runtime*>(user);
        UnitInfoPanel panel;
        try {
            // The panel's art is the common GUI art: its face and its
            // button's picture, as the panel names no GAF of its own.
            panel.screen = renderer::load_screen(
                self.assets_,
                {oa::data::defs::gui_path(name), "", "palettes/guipal.pal", "", kUnitInfoArt}
            );
        } catch (const std::exception& error) {
            std::cerr << "unit info panel unavailable: " << error.what() << '\n';
            return false;
        }
        auto& gadgets = panel.screen->layout.gadgets;
        if (gadgets.empty())
            return false;
        // The panel is centred right of the HUD strip, as 3.1c places it
        // whatever position its file gives; the controls lie in it.
        auto& root = gadgets.front().common;
        oa::ui::gui_input::place_root(
            root.x,
            root.y,
            root.width,
            root.height,
            oa::ui::gui_input::panel_flag::beside_hud | oa::ui::gui_input::panel_flag::first_draw,
            kCanvasWidth,
            kCanvasHeight,
            kBattlefieldLeft
        );
        panel.root = root;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            gadgets[index].common.x = static_cast<int16_t>(gadgets[index].common.x + panel.root.x);
            gadgets[index].common.y = static_cast<int16_t>(gadgets[index].common.y + panel.root.y);
        }
        // The panel names no picture of its own, so its face is the common
        // GUI art's BackTile, drawn in the game palette.
        auto& background = panel.screen->background;
        background.width = static_cast<uint32_t>(kCanvasWidth);
        background.height = static_cast<uint32_t>(kCanvasHeight);
        background.rgb.assign(static_cast<std::size_t>(kCanvasWidth * kCanvasHeight * 3), 0);
        if (std::any_of(self.match_palette_.begin(), self.match_palette_.end(), [](uint8_t b) {
                return b != 0;
            }))
            background.palette = self.match_palette_;
        if (const auto* tile = self.gaf_sequence(panel.screen->shared_sprites, kBackTile))
            draw_back_tile(
                background,
                panel.root,
                *tile,
                background.palette ? *background.palette : panel.screen->gui_palette
            );
        self.unit_info_panel_ = std::move(panel);
        self.match_->state().game.frame_flags =
            static_cast<uint16_t>(self.match_->state().game.frame_flags | hud::kFrameUnitInfoOpen);
        return true;
    };
    hud::PanelControls controls{};
    controls.user = this;
    controls.find = [](void* user, const char* name) {
        auto& self = *static_cast<Runtime*>(user);
        if (!self.unit_info_panel_ || !self.unit_info_panel_->screen)
            return int32_t{-1};
        const auto& gadgets = self.unit_info_panel_->screen->layout.gadgets;
        for (std::size_t index = 0; index < gadgets.size(); ++index)
            if (gadgets[index].common.name == name)
                return static_cast<int32_t>(index);
        return int32_t{-1};
    };
    controls.set_text = [](void* user, int32_t index, const char* text) {
        auto& self = *static_cast<Runtime*>(user);
        auto& gadgets = self.unit_info_panel_->screen->layout.gadgets;
        if (index < 0 || static_cast<std::size_t>(index) >= gadgets.size())
            return;
        if (auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(
                &gadgets[static_cast<std::size_t>(index)].fields
            ))
            label->text = text;
    };
    hud::UnitInfoHost host{};
    host.user = this;
    // The panel's headings, labels and units in the game's language, as
    // gamedata\translate.tdf gives them.
    host.localize = [](void* user, const char* text) -> const char* {
        auto& self = *static_cast<Runtime*>(user);
        self.unit_panel_word_ = self.translate_ui(text);
        return self.unit_panel_word_.c_str();
    };
    host.add_label = [](void* user, const char* text, int16_t x, int16_t y, uint32_t) {
        auto& self = *static_cast<Runtime*>(user);
        if (!self.unit_info_panel_ || !self.unit_info_panel_->screen)
            return;
        const auto& root = self.unit_info_panel_->root;
        oa::ui::gui_layout::Gadget label;
        label.common.type = oa::ui::gui_layout::GadgetType::label;
        label.common.x = static_cast<int16_t>(root.x + x);
        label.common.y = static_cast<int16_t>(root.y + y);
        label.common.width = static_cast<int16_t>(std::max(1, root.width - x));
        label.common.height = kUnitInfoLabelHeight;
        label.common.active = 1;
        oa::ui::gui_layout::LabelFields fields;
        fields.text = text;
        label.fields = std::move(fields);
        self.unit_info_panel_->screen->layout.gadgets.push_back(std::move(label));
    };
    host.set_picture = [](void* user, const char* path) {
        auto& self = *static_cast<Runtime*>(user);
        if (!self.unit_info_panel_)
            return;
        self.unit_info_panel_->picture_path = path;
        // The picture in the language's folder when the game data has it
        // there (unitpics-German), as 3.1c looks first.
        if (const auto variant = oa::data::languages::language_folder_path(path);
            variant && self.assets_.file_size(*variant) > 0)
            self.unit_info_panel_->picture_path = *variant;
    };
    host.free_picture = [](void* user) {
        auto& self = *static_cast<Runtime*>(user);
        if (self.unit_info_panel_)
            self.unit_info_panel_->picture_path.clear();
    };
    if (!hud::open_unit_info_panel(
            world,
            type,
            static_cast<int32_t>(oa::sim::messages::ticks_per_second),
            loader,
            controls,
            host
        )) {
        unit_info_panel_.reset();
        return false;
    }
    // The panel is drawn once, its picture copied at HOTR at its own size.
    // Each button shows the letter its caption gives it on the panel's
    // first draw, underlined.
    auto& panel = *unit_info_panel_;
    auto buttons = unit_info_button_presentations(panel.screen->layout.gadgets);
    try {
        std::vector<renderer::DrawFault> faults;
        panel.frame = renderer::render_screen(*panel.screen, buttons, {}, &faults);
        for (const auto& fault : faults)
            report_data_fault("unit info panel: " + renderer::describe_draw_fault(fault));
    } catch (const std::exception& error) {
        std::cerr << "unit info panel: " << error.what() << '\n';
        panel.frame = {};
    }
    const oa::ui::gui_layout::Gadget* picture_area = nullptr;
    for (const auto& gadget : panel.screen->layout.gadgets)
        if (gadget.common.name == kUnitInfoPicture)
            picture_area = &gadget;
    if (picture_area != nullptr && !panel.picture_path.empty() && !panel.frame.rgb.empty()) {
        auto path = panel.picture_path;
        std::replace(path.begin(), path.end(), '\\', '/');
        try {
            const auto picture =
                oa::ui::decoded::require(oa::decode_pcx(assets_.read(path).bytes), path);
            // Where the picture lands, cut to the frame.
            const int left = std::max(0, static_cast<int>(picture_area->common.x));
            const int top = std::max(0, static_cast<int>(picture_area->common.y));
            const int right = static_cast<int>(std::min<int64_t>(
                int64_t{picture_area->common.x} + picture.width, int64_t{panel.frame.width}
            ));
            const int bottom = static_cast<int>(std::min<int64_t>(
                int64_t{picture_area->common.y} + picture.height, int64_t{panel.frame.height}
            ));
            if (left < right && top < bottom)
                panel.picture = {left, top, right - left, bottom - top};
            const auto& palette = panel.screen->background.palette;
            for (uint32_t row = 0; row < picture.height; ++row)
                for (uint32_t column = 0; column < picture.width; ++column) {
                    const auto x = picture_area->common.x + static_cast<int>(column);
                    const auto y = picture_area->common.y + static_cast<int>(row);
                    if (x < 0 || y < 0 || x >= static_cast<int>(panel.frame.width) ||
                        y >= static_cast<int>(panel.frame.height))
                        continue;
                    const auto at = static_cast<std::size_t>(row) * picture.width + column;
                    auto* out =
                        panel.frame.rgb.data() + (static_cast<std::size_t>(y) * panel.frame.width +
                                                  static_cast<std::size_t>(x)) *
                                                     3U;
                    // The picture's colour indices are the game palette's.
                    if (palette && at < picture.indices.size()) {
                        const auto entry = static_cast<std::size_t>(picture.indices[at]) * 4U;
                        out[0] = (*palette)[entry];
                        out[1] = (*palette)[entry + 1];
                        out[2] = (*palette)[entry + 2];
                    } else if (at * 3U + 2U < picture.rgb.size()) {
                        out[0] = picture.rgb[at * 3U];
                        out[1] = picture.rgb[at * 3U + 1];
                        out[2] = picture.rgb[at * 3U + 2];
                    }
                }
        } catch (const std::exception& error) {
            std::cerr << "unit info picture " << path << " unavailable: " << error.what() << '\n';
        }
    }
    status_ = "Unit info";
    return true;
}

void Runtime::close_unit_info() {
    if (!unit_info_panel_)
        return;
    oa::ui::hud::UnitInfoHost host{};
    host.user = this;
    host.free_picture = [](void* user) {
        auto& self = *static_cast<Runtime*>(user);
        if (self.unit_info_panel_)
            self.unit_info_panel_->picture_path.clear();
    };
    // A panel closing asks for nothing more.
    if (match_)
        std::ignore = oa::ui::hud::unit_info_panel_click(match_->state().game, nullptr, host, {});
    unit_info_panel_.reset();
}

void Runtime::press_unit_info_done() {
    if (!unit_info_panel_ || !match_)
        return;
    oa::ui::hud::HudEvents events{};
    events.user = this;
    events.play_sound = [](void* user, const char* name) {
        static_cast<Runtime*>(user)->play_ui_sound(name, 0);
    };
    if (oa::ui::hud::unit_info_panel_click(match_->state().game, kUnitInfoDone, {}, events) ==
        oa::ui::hud::UnitInfoClick::done)
        close_unit_info();
}

std::optional<oa::ui::display_layout::Rect> Runtime::unit_info_area() const {
    if (!unit_info_panel_ || match_layout_.scale <= 0.0 ||
        oa::ui::display_layout::placed_mode(match_layout_))
        return std::nullopt;
    const auto& root = unit_info_panel_->root;
    if (root.width <= 0 || root.height <= 0)
        return std::nullopt;
    const auto scaled = [this](int32_t value) {
        return std::max(
            1, static_cast<int32_t>(std::lround(static_cast<double>(value) * match_layout_.scale))
        );
    };
    const auto width = scaled(root.width);
    const auto height = scaled(root.height);
    int16_t x = 0;
    int16_t y = 0;
    oa::ui::gui_input::place_root(
        x,
        y,
        width,
        height,
        oa::ui::gui_input::panel_flag::beside_hud | oa::ui::gui_input::panel_flag::first_draw,
        match_layout_.width,
        match_layout_.height,
        match_layout_.left
    );
    return oa::ui::display_layout::Rect{x, y, width, height};
}

std::optional<oa::ui::display_layout::Point> Runtime::unit_info_point(float x, float y) const {
    if (!unit_info_panel_ || !unit_info_panel_->screen)
        return std::nullopt;
    const auto& root = unit_info_panel_->root;
    const auto column = static_cast<int>(x);
    const auto row = static_cast<int>(y);
    // The point in the panel's own pixels: on the phone layout through the
    // region it shows in, elsewhere through where it shows over the
    // battlefield.
    auto point = oa::ui::display_layout::canvas_to_source(match_layout_, column, row);
    if (!oa::ui::display_layout::placed_mode(match_layout_)) {
        const auto area = unit_info_area();
        if (!area || column < area->x || row < area->y || column >= area->x + area->width ||
            row >= area->y + area->height)
            return std::nullopt;
        point.x = root.x + (column - area->x) * root.width / area->width;
        point.y = root.y + (row - area->y) * root.height / area->height;
    }
    if (point.x < root.x || point.y < root.y || point.x >= root.x + root.width ||
        point.y >= root.y + root.height)
        return std::nullopt;
    return point;
}

bool Runtime::click_unit_info(float x, float y) {
    const auto point = unit_info_point(x, y);
    if (!point)
        return false;
    for (const auto& gadget : unit_info_panel_->screen->layout.gadgets) {
        const auto& control = gadget.common;
        if (control.name == kUnitInfoDone && point->x >= control.x && point->y >= control.y &&
            point->x < control.x + control.width && point->y < control.y + control.height) {
            press_unit_info_done();
            break;
        }
    }
    return true;
}

bool Runtime::unit_info_pointer(const SDL_Event& event, float x, float y) {
    const bool pressed = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if ((!pressed && event.type != SDL_EVENT_MOUSE_BUTTON_UP) ||
        (event.button.button != SDL_BUTTON_LEFT && event.button.button != SDL_BUTTON_RIGHT))
        return false;
    if (!pressed) {
        // The release of a press the panel took is the panel's wherever it
        // comes up: over the panel it clicks it, so OK closes it.
        if (unit_info_pressed_button_ != event.button.button)
            return false;
        unit_info_pressed_button_ = 0;
        std::ignore = click_unit_info(x, y);
        return true;
    }
    unit_info_pressed_button_ = 0;
    if (!unit_info_panel_ || screen_ != Screen::match || match_paused_ || match_finished_)
        return false;
    // A press on the panel is the panel's alone: it starts no box and gives
    // no order.
    if (unit_info_point(x, y)) {
        unit_info_pressed_button_ = event.button.button;
        return true;
    }
    // The panel over the order panel takes the pointer from it, as in 3.1c:
    // the side column's buttons take no press until it closes, while the
    // battlefield and the radar take theirs.
    return hovered_.has_value();
}

void Runtime::draw_unit_info_panel() {
    // On the phone layout the panel shows through its placed region
    // (refresh_placed_hud_regions), over the touch controls.
    if (oa::ui::display_layout::placed_mode(match_layout_))
        return;
    if (!unit_info_panel_ || unit_info_panel_->frame.rgb.empty())
        return;
    const auto area = unit_info_area();
    if (!area)
        return;
    // The panel keeps the interface's scale, centred right of the side
    // column as 3.1c centres it right of the HUD strip on its screen.
    const auto& root = unit_info_panel_->root;
    const auto at = canvas_paint(area->x, area->y);
    scale_blit(
        paint_target(),
        unit_info_panel_->frame,
        at.x,
        at.y,
        area->width,
        area->height,
        root.x,
        root.y,
        root.width,
        root.height
    );
    // The unit's picture is drawn again by the processor's filter for the
    // interface's pictures, over the pixels NEAREST gave it: the text and
    // the frame around it stay as they are drawn. At a whole-number scale
    // NEAREST is that filter.
    const auto& picture = unit_info_panel_->picture;
    if (picture.width <= 0 || picture.height <= 0 || root.width <= 0 || root.height <= 0 ||
        render_policy::processor_chrome_filter(match_layout_.scale) ==
            render_policy::ScaleFilter::nearest)
        return;
    // The panel's columns from the picture's first to past its last, and
    // the first pixel NEAREST draws from each: pixel i shows the column
    // i * width / area width, rounded down.
    const auto first_pixel = [](int64_t column, int64_t pixels, int64_t columns) {
        return static_cast<int>((column * pixels + columns - 1) / columns);
    };
    const int64_t left = int64_t{picture.x} - root.x;
    const int64_t top = int64_t{picture.y} - root.y;
    if (left < 0 || top < 0 || left + picture.width > root.width ||
        top + picture.height > root.height)
        return;
    const int x0 = first_pixel(left, area->width, root.width);
    const int x1 = first_pixel(left + picture.width, area->width, root.width);
    const int y0 = first_pixel(top, area->height, root.height);
    const int y1 = first_pixel(top + picture.height, area->height, root.height);
    scale_chrome_blit(
        paint_target(),
        unit_info_panel_->frame,
        {picture.x,
         picture.y,
         picture.width,
         picture.height,
         at.x + x0,
         at.y + y0,
         x1 - x0,
         y1 - y0},
        match_layout_.scale
    );
}

void Runtime::ensure_talk_panel() {
    if (talk_layout_)
        return;
    try {
        const auto bytes = assets_.read(oa::data::defs::gui_path("talk.gui")).bytes;
        auto parsed =
            oa::ui::gui_layout::parse(bytes, oa::ui::gui_layout::game_translation_lookup());
        if (!parsed.ok())
            throw std::runtime_error(
                parsed.error ? parsed.error->message : "TALK.GUI parse failed"
            );
        talk_layout_ = std::move(*parsed.layout);
    } catch (const std::exception& error) {
        std::cerr << "TALK.GUI unavailable: " << error.what() << '\n';
        talk_layout_.emplace();
        return;
    }
    append_gaf_file(match_talk_, "anims/talk.gaf");
}

namespace {

/// The columns between the chat line's box and its text, and the rows above
/// and below the TALK field the line may take, or that a line risen over
/// the battlefield keeps clear above and below it, in source pixels.
constexpr int kChatTextInset = 2;
/// The palette colour of the chat line's text.
constexpr uint8_t kChatTextColor = 255;

} // namespace

std::optional<Runtime::HudRect> Runtime::chat_text_box() {
    // Under a silent player's window the line is typed in the window's field.
    if (silent_player_shown() && match_hud_ && !match_hud_->layout.gadgets.empty()) {
        const auto& gadgets = match_hud_->layout.gadgets;
        for (std::size_t index = 1; index < gadgets.size(); ++index) {
            const auto& common = gadgets[index].common;
            if (common.active != 0 && common.type == oa::ui::gui_layout::GadgetType::text_box)
                return HudRect{common.x, common.y, common.width, common.height};
        }
        return std::nullopt;
    }
    ensure_talk_panel();
    if (!talk_layout_ || talk_layout_->gadgets.empty())
        return std::nullopt;
    const auto& root = talk_layout_->gadgets.front().common;
    const int origin_x = root.x;
    const int origin_y = root.y < 0 ? kCanvasHeight + root.y : root.y;
    for (const auto& gadget : talk_layout_->gadgets) {
        const auto& common = gadget.common;
        if (&common != &root && common.type == oa::ui::gui_layout::GadgetType::text_box)
            return HudRect{origin_x + common.x, origin_y + common.y, common.width, common.height};
    }
    return std::nullopt;
}

std::optional<oa::present::TextLayers> Runtime::chat_line_layers(
    int scale, int width, std::optional<oa::present::TextUnderline>* composition
) {
    if (composition != nullptr)
        composition->reset();
    const oa::formats::fnt::Font* font = match_label_font();
    if (font == nullptr)
        return std::nullopt;
    const std::string line = typed_game_text(chat_buffer_ + chat_composition_) + "_";
    const auto runs = renderer::split_game_text(line, renderer::fnt_font_characters(*font), true);
    if (runs.size() != 1 || !runs.front().modern)
        return std::nullopt;
    // The line being typed shows its end, the cursor with it, when it is
    // wider than its box; its box is its background.
    const auto& run = runs.front();
    const auto face = renderer::fnt_font_face(*font);
    const int32_t room = width - 2 * oa::present::text_border(scale, run.size);
    const std::size_t from = oa::present::modern_text_tail(run.text, face, scale, run.size, room);
    const std::string_view shown = std::string_view(run.text).substr(from);
    // The composition follows the typed text in the line, as much of it as
    // the line shows.
    if (composition != nullptr && !chat_composition_.empty()) {
        const bool utf8 = game_text_utf8();
        const std::size_t typed =
            oa::present::decode_game_text(typed_game_text(chat_buffer_), utf8).size();
        const std::size_t composed =
            typed + oa::present::decode_game_text(typed_game_text(chat_composition_), utf8).size();
        if (composed > from)
            *composition = oa::present::modern_text_underline(
                shown, face, scale, run.size, std::max(typed, from) - from, composed - from
            );
    }
    return oa::present::modern_text(shown, face, scale, run.size, false);
}

void Runtime::underline_typed_composition(
    const oa::formats::fnt::Font& font,
    int x,
    int y,
    std::string_view before,
    std::string_view composition,
    int scale
) {
    if (composition.empty())
        return;
    // On the line's last row, under the composition's characters.
    const int left = x + match_text_width(font, typed_game_text(before), scale);
    const int width = match_text_width(font, typed_game_text(composition), scale);
    const int row = y + (static_cast<int>(oa::formats::fnt::line_height(font)) - 1 -
                         oa::formats::fnt::row_lift(font)) *
                            scale;
    fill_hud_rect(left, row, width, scale, kChatTextColor);
}

void Runtime::draw_chat_entry() {
    if (!chat_composing_)
        return;
    // With the touch controls on, the line stands over the battlefield in
    // the overlays' area instead (draw_risen_chat_line), on a phone, whose
    // HUD shows no bottom bar, and on a tablet alike.
    if (touch_controls_active())
        return;
    // The line in its box. In the modern fonts it is drawn at the text size,
    // centred on the box while the box and the rows above and below it hold
    // it; a taller line rises over the battlefield (draw_risen_chat_line).
    // The input method's composition is underlined.
    const auto draw_line = [this](int x, int y, int width, int height) {
        std::optional<oa::present::TextUnderline> composition;
        if (const auto layers = chat_line_layers(1, width - 2 * kChatTextInset, &composition)) {
            if (layers->height <= height + 2 * kChatTextInset) {
                const int baseline = y + (height - layers->height) / 2 + layers->baseline;
                std::ignore = paint_modern_text(
                    *layers, x + kChatTextInset, baseline, palette_rgb(kChatTextColor)
                );
                if (composition)
                    fill_hud_rect(
                        x + kChatTextInset + composition->left,
                        baseline + composition->row,
                        composition->width,
                        composition->thickness,
                        kChatTextColor
                    );
            }
            return;
        }
        const oa::formats::fnt::Font* font = match_label_font();
        const int text_h =
            font != nullptr ? static_cast<int>(oa::formats::fnt::line_height(*font)) : 0;
        draw_hud_label(
            x + kChatTextInset,
            y + (height - text_h) / 2,
            typed_game_text(chat_buffer_ + chat_composition_) + "_",
            kChatTextColor
        );
        if (font != nullptr)
            underline_typed_composition(
                *font,
                x + kChatTextInset,
                y + (height - text_h) / 2,
                chat_buffer_,
                chat_composition_,
                1
            );
    };
    // Under a silent player's window the line is typed in the window's
    // field, and the bottom bar keeps its own face.
    if (silent_player_shown()) {
        if (const auto box = chat_text_box())
            draw_line(box->x, box->y, box->width, box->height);
        return;
    }
    ensure_talk_panel();
    if (talk_layout_->gadgets.empty())
        return;
    const auto& root = talk_layout_->gadgets.front().common;
    const int origin_x = root.x;
    const int origin_y = root.y < 0 ? kCanvasHeight + root.y : root.y;
    for (const auto& gadget : talk_layout_->gadgets) {
        const auto& common = gadget.common;
        if (&common == &root)
            continue;
        const int x = origin_x + common.x;
        const int y = origin_y + common.y;
        if (common.type == oa::ui::gui_layout::GadgetType::text_box) {
            draw_line(x, y, common.width, common.height);
            continue;
        }
        // CONSOLE is the TALK.GAF picture of the same name.
        const auto* sequence = gaf_sequence(match_talk_, common.name);
        if (sequence == nullptr || sequence->frames.empty())
            continue;
        if (const auto rendered = oa::formats::gaf::render_normal(sequence->frames.front());
            rendered.ok())
            blit_gaf_source(*rendered.frame, x, y);
    }
}

void Runtime::draw_risen_chat_line() {
    if (!chat_composing_)
        return;
    // With the touch controls on, every line stands over the battlefield
    // (draw_chat_entry leaves the TALK field alone then); without them only
    // a line taller than the TALK field and the rows round it rises.
    const bool touch = touch_controls_active();
    std::optional<HudRect> box;
    if (!touch) {
        box = chat_text_box();
        if (!box)
            return;
        const auto in_box = chat_line_layers(1, box->width - 2 * kChatTextInset);
        if (!in_box || in_box->height <= box->height + 2 * kChatTextInset)
            return;
    }
    // Across the overlays' area (the battlefield, or with the touch controls
    // on the part of it they leave clear), standing on its bottom edge, the
    // text from the column the field's text starts at, or from the area's
    // left with the touch controls on; in canvas pixels.
    namespace layout = oa::ui::display_layout;
    const int scale = hud_text_scale();
    const auto area = overlay_area();
    const int left = area.x;
    const int right = area.x + area.width;
    const int inset = kChatTextInset * scale;
    int pen = left + inset;
    if (box) {
        const auto field = layout::source_to_canvas(
            match_layout_, box->x + kChatTextInset, layout::kSourceBottomBarY
        );
        pen = std::clamp(field.x, left + inset, right);
    }
    std::optional<oa::present::TextUnderline> composition;
    const auto layers = chat_line_layers(scale, right - pen - inset, &composition);
    if (right <= left)
        return;
    const int bottom = area.y + area.height;
    // Standing on the area's bottom edge, or where the player put the line
    // (Arrange overlays).
    const auto placed_at = [&](int top) {
        const layout::Rect shown = oa_layer().overlay_shown(
            overlay_placement::chat_line, {left, top, right - left, bottom - top}
        );
        return canvas_paint(shown.x, shown.y);
    };
    if (layers) {
        const int top = std::max(bottom - layers->height - 2 * inset, area.y);
        const auto at = placed_at(top);
        fill_hud_rect(at.x, at.y, right - left, bottom - top, view_rules::chat_backdrop_color);
        const int baseline = at.y + inset + layers->baseline;
        std::ignore =
            paint_modern_text(*layers, at.x + pen - left, baseline, palette_rgb(kChatTextColor));
        // The input method's composition is underlined.
        if (composition)
            fill_hud_rect(
                at.x + pen - left + composition->left,
                baseline + composition->row,
                composition->width,
                composition->thickness,
                kChatTextColor
            );
        return;
    }
    // The game's fonts draw the line: with the touch controls on it stands
    // in the overlays' area all the same, as much of its end as fits, the
    // cursor after it, on the same box.
    const oa::formats::fnt::Font* font = touch ? match_label_font() : nullptr;
    if (font == nullptr)
        return;
    const std::string typed = chat_buffer_ + chat_composition_;
    const int room = right - pen - inset;
    std::size_t from = 0;
    std::string line = typed_game_text(typed) + "_";
    while (from < typed.size() && match_text_width(*font, line, scale) > room) {
        const auto character = oa::present::utf8_sequence(std::string_view(typed).substr(from));
        from += std::max<std::size_t>(character.bytes, 1);
        line = typed_game_text(std::string_view(typed).substr(from)) + "_";
    }
    const int text_height = static_cast<int>(oa::formats::fnt::line_height(*font)) * scale;
    const int top = std::max(bottom - text_height - 2 * inset, area.y);
    const auto at = placed_at(top);
    fill_hud_rect(at.x, at.y, right - left, bottom - top, view_rules::chat_backdrop_color);
    draw_match_text(font, at.x + pen - left, at.y + inset, line, kChatTextColor, scale);
    // The input method's composition, as much of it as the line shows, is
    // underlined.
    const std::size_t composed = std::max(chat_buffer_.size(), from);
    if (!chat_composition_.empty() && composed < typed.size())
        underline_typed_composition(
            *font,
            at.x + pen - left,
            at.y + inset,
            std::string_view(typed).substr(from, composed - from),
            std::string_view(typed).substr(composed),
            scale
        );
}

namespace {

// UI colours of the drag box's outer and inset outlines.
constexpr uint8_t kDragBoxOuterColor = 15;
constexpr uint8_t kDragBoxInnerColor = 0;

} // namespace

std::optional<std::array<int32_t, 3>> Runtime::match_pointer_ground(float x, float y) {
    if (live_renderer_active()) {
        const auto point = live_ground_point(x, y);
        if (!point)
            return std::nullopt;
        return std::array<int32_t, 3>{(*point)[0] >> 16, (*point)[1] >> 16, (*point)[2] >> 16};
    }
    if (!match_ || !selected_tnt_)
        return std::nullopt;
    const auto viewport = live_viewport(match_camera_x_, match_camera_z_);
    const oa::present::world_renderer::ScreenPoint pointer{
        std::clamp(
            static_cast<int32_t>(x),
            match_layout_.left,
            match_layout_.left + match_layout_.battlefield_width() - 1
        ),
        std::clamp(
            static_cast<int32_t>(y),
            match_layout_.top,
            match_layout_.top + match_layout_.battlefield_height() - 1
        )
    };
    // The map pixel drawn under the pointer. Where the view may show past
    // the map's edges, the box reaches as far as it shows.
    const auto map = map_pixel_drawn_at(viewport, pointer);
    if (!map)
        return std::nullopt;
    const oa::sim::unit_movement::Terrain terrain(*selected_tnt_);
    const auto ground = oa::sim::gameplay_input::drag_box_corner(
        terrain,
        static_cast<int32_t>(map->x),
        static_cast<int32_t>(map->y),
        static_cast<int32_t>(selected_tnt_->attribute_width * 16U),
        static_cast<int32_t>(selected_tnt_->attribute_height * 16U),
        past_map_edge_share() > 0.0
    );
    const auto whole = [](int32_t fixed) {
        return static_cast<int32_t>(static_cast<int16_t>(fixed >> 16));
    };
    return std::array<int32_t, 3>{whole(ground.x), whole(ground.y), whole(ground.z)};
}

void Runtime::track_match_drag() {
    if (!match_drag_)
        return;
    if (const auto ground = match_pointer_ground(match_pointer_x_, match_pointer_y_))
        match_drag_->end = *ground;
}

std::array<oa::present::world_renderer::ScreenPoint, 2> Runtime::match_drag_corners(
    const oa::present::world_renderer::BattlefieldViewport& viewport
) const {
    if (live_renderer_active() && match_drag_)
        return {
            live_project_world(
                static_cast<float>(match_drag_->start[0]),
                static_cast<float>(match_drag_->start[1]),
                static_cast<float>(match_drag_->start[2])
            ),
            live_project_world(
                static_cast<float>(match_drag_->end[0]),
                static_cast<float>(match_drag_->end[1]),
                static_cast<float>(match_drag_->end[2])
            )
        };
    const double scale = viewport.scale == 0.0F ? 1.0 : static_cast<double>(viewport.scale);
    const auto project = [&](const std::array<int32_t, 3>& point) {
        return oa::present::world_renderer::ScreenPoint{
            viewport.destination_x +
                static_cast<int32_t>(
                    std::lround((point[0] - static_cast<int32_t>(viewport.source_x)) * scale)
                ),
            viewport.destination_y +
                static_cast<int32_t>(std::lround(
                    (point[2] - (point[1] >> 1) - static_cast<int32_t>(viewport.source_y)) * scale
                ))
        };
    };
    if (!match_drag_)
        return {};
    return {project(match_drag_->start), project(match_drag_->end)};
}

int32_t Runtime::drag_click_pixels() const {
    const uint32_t threshold = engine_settings_ != nullptr
                                   ? engine_settings_->current.drag_threshold
                                   : oa::ui::key_bindings::drag_threshold_least;
    return static_cast<int32_t>(threshold);
}

uint32_t Runtime::drag_click_ticks() const {
    return oa::ui::key_bindings::drag_click_ticks(static_cast<uint32_t>(drag_click_pixels()));
}

bool Runtime::match_drag_is_click() const {
    if (!match_drag_)
        return true;
    const int32_t pixels = drag_click_pixels();
    if (live_renderer_active()) {
        const auto corners = match_drag_corners(live_viewport(match_camera_x_, match_camera_z_));
        return std::abs(corners[0].x - corners[1].x) < pixels &&
               std::abs(corners[0].y - corners[1].y) < pixels;
    }
    const auto released = static_cast<int32_t>(frontend_tick());
    return released < static_cast<int32_t>(match_drag_->pressed_tick + drag_click_ticks()) &&
           std::abs(match_drag_->start[0] - match_drag_->end[0]) < pixels &&
           std::abs(match_drag_->start[2] - match_drag_->end[2]) < pixels;
}

void Runtime::draw_selection_band(
    oa::present::world_renderer::Surface& destination,
    const oa::present::world_renderer::BattlefieldViewport& viewport
) {
    if (!match_drag_)
        return;
    ensure_ui_colors();
    const auto [from, to] = match_drag_corners(viewport);
    int x1 = std::min(from.x, to.x), y1 = std::min(from.y, to.y);
    int x2 = std::max(from.x, to.x), y2 = std::max(from.y, to.y);
    for (const auto color : {kDragBoxOuterColor, kDragBoxInnerColor}) {
        const auto rgb = ui_color_rgb(color);
        draw_match_line(destination, x1, y1, x2, y1, rgb);
        draw_match_line(destination, x2, y1, x2, y2, rgb);
        draw_match_line(destination, x1, y2, x2, y2, rgb);
        draw_match_line(destination, x1, y1, x1, y2, rgb);
        ++x1;
        ++y1;
        --x2;
        --y2;
    }
}

void Runtime::cycle_selected_primary(bool reverse) {
    if (!match_ || selected_match_unit_ == 0)
        return;
    std::vector<uint16_t> ids;
    for (const auto& slot : match_->world().slots) {
        if (slot.unit != nullptr && (slot.unit->flags & OA_UNIT_FLAG_SELECTED) != 0)
            ids.push_back(slot.unit_index);
    }
    if (ids.size() < 2)
        return;
    auto it = std::find(ids.begin(), ids.end(), selected_match_unit_);
    if (it == ids.end())
        it = ids.begin();
    if (reverse) {
        if (it == ids.begin())
            it = ids.end();
        --it;
    } else {
        ++it;
        if (it == ids.end())
            it = ids.begin();
    }
    selected_match_unit_ = *it;
    apply_match_hud_for_selection();
    status_ = unit_info_name(selected_match_unit_);
}

void Runtime::center_camera_on_unit(uint16_t id) {
    if (!match_ || id == 0)
        return;
    const auto* unit = match_->world().slots[id].unit;
    if (unit == nullptr)
        return;
    const int32_t x = static_cast<int32_t>(unit->position[0] >> 16);
    int32_t z = static_cast<int32_t>(unit->position[2] >> 16);
    // Photo mode centres the place the unit is drawn. Play keeps the ground
    // point, as 3.1c does.
    if (photo_mode()) {
        const int32_t height = static_cast<int32_t>(unit->position[1] >> 16);
        z -= height / 2;
    }
    set_camera_position(x - visible_map_width() / 2, z - visible_map_height() / 2, 0);
}

void Runtime::apply_match_hud_for_selection() {
    // An open menu, or the outcome, keeps its panel; the menu's closing shows
    // the page for the selection then.
    if (match_paused_)
        return;
    if (selected_match_unit_ == 0) {
        match_build_page_ = 0;
        show_match_orders_page();
        return;
    }
    // The panel opens on the page the unit shows, as 3.1c does: every unit
    // of a type with a build page shows its first one from its creation, a
    // missile silo's weapon page as well as a factory's, and ORDERS, BUILD
    // and the page keys change what it shows. A type with no build pages
    // shows the general page, and so do several units selected, with BUILD
    // and ORDERS greyed.
    const auto page = match_panel_page();
    if (page == 0) {
        show_match_orders_page();
        return;
    }
    // The unit's page opens as it is, not as a step from the page shown. A
    // kept page that cannot be shown is passed over for the next that can,
    // which the unit keeps instead.
    if (open_match_build_page(page))
        return;
    if (auto* unit = match_panel_unit())
        turn_match_build_page(*unit, true, false);
}

} // namespace oa::app
