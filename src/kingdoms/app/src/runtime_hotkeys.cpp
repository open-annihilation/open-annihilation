// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's keys: Escape, the installed key table, the modifiers, and taking
// one input event.

#include "match_setup.hpp"

#include "match_keys.hpp"
#include "menu_controls.hpp"
#include "pad_menus.hpp"
#include "runtime_camera.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/app/shell/hud_scale.hpp"
#include "oa/ui/engine_settings/escape.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/pointer_events.hpp"
#include "oa/ui/touch_hud.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace match_calls {

void map_scaled_pointer(Setup& state, int32_t& x, int32_t& y) {
    if (state.panel_scale <= 1 || !state.software || !state.software->hud_sheet)
        return;
    const auto laid =
        oa::app::hud_window(state.window_width, state.window_height, state.hud_scaling);
    const auto& sheet = *state.software->hud_sheet;
    (void)oa::app::map_laid_hud_pointer(x, y, laid, [&](int32_t column, int32_t row) {
        if (column < 0 || row < 0 || column >= sheet.width() || row >= sheet.height())
            return false;
        const auto at = static_cast<std::size_t>(row) * static_cast<std::size_t>(sheet.stride()) +
                        static_cast<std::size_t>(column);
        return sheet.pixels()[at] != 0;
    });
}

} // namespace match_calls

namespace {

/// What the battle has for Escape to take back.
oa::ui::engine_settings::EscapeState escape_state(Setup& state) {
    constexpr uint8_t normal_order = 1;
    bool selected = false;
    visit_selected(state, [&](const KingdomsUnit&) { selected = true; });
    return {
        // An open console line is a panel Escape closes before it opens the menu.
        .panel_open = state.network_box() != nullptr || state.unit_info != nullptr ||
                      console_line_open(state),
        .order_armed = state.game.order_mode != normal_order,
        .selected = selected
    };
}

/// What the selected units can do between them.
struct SelectionAbilities {
    bool selected{};     ///< a unit is selected
    uint32_t any{};      ///< the capability flags at least one selected unit has
    uint32_t every{~0U}; ///< the capability flags all selected units have
    bool cloak{};        ///< at least one selected unit has a cloak cost
};

/// Returns whether the selection can take an order.
///
/// @param context the SelectionAbilities of a selection of at least one unit
/// @param order the order
/// @return whether one selected unit can take it; for heal, whether every one can build
bool selection_can(void* context, oa::ui::touch_hud::Order order) {
    using oa::ui::touch_hud::Order;
    const auto& selection = *static_cast<const SelectionAbilities*>(context);
    const auto any = [&](uint32_t flag) { return (selection.any & flag) != 0; };
    switch (order) {
    case Order::move:
        return any(OA_KINGDOMS_CAP_CAN_MOVE);
    case Order::attack:
        return any(OA_KINGDOMS_CAP_WEAPON1);
    case Order::patrol:
        return any(OA_KINGDOMS_CAP_CAN_PATROL);
    case Order::guard:
        return any(OA_KINGDOMS_CAP_CAN_GUARD);
    case Order::stop:
        return any(OA_KINGDOMS_CAP_CAN_STOP);
    case Order::blast:
        return any(OA_KINGDOMS_CAP_CAN_DGUN);
    case Order::load:
    case Order::unload:
        return any(OA_KINGDOMS_CAP_CAN_TRANSPORT);
    case Order::capture:
        return any(OA_KINGDOMS_CAP_CAN_CAPTURE);
    case Order::reclaim:
        return any(OA_KINGDOMS_CAP_CAN_RECLAIM);
    case Order::repair:
        return any(OA_KINGDOMS_CAP_BUILDER);
    case Order::heal:
        return (selection.every & OA_KINGDOMS_CAP_BUILDER) != 0;
    }
    return false;
}

/// Runs a key of the battle's own, or the commands given, on the battle desktop.
/// @param[in,out] state the battle
/// @param code the key as the installed key table numbers it
/// @param commands the commands to run whatever their key, or empty for the key's own
void run_battle_key(Setup& state, int32_t code, std::string_view commands = {}) {
    BattleGesture input(state);
    const ui::console::CommandDesktop lent(state.commands.state, input.desktop);
    if (!commands.empty()) {
        ui::console::console_exec_key_commands(state.commands.state, commands);
    } else {
        state.pending_key = code;
        state.hooks.dispatch_keys(&state);
    }
}

/// Closes the battle's own menu, with the exit box over it, and plays on.
/// @param[in,out] state the battle whose menu is open
void close_pause_menu(Setup& state) {
    state.exit_menu.reset();
    BattleGesture input(state);
    state.pause_menu->update_battle_hold(
        *state.battle_controls, input.desktop, state.hooks.session_kind(&state, state.game.mission)
    );
    state.pause_menu.reset();
    if (state.pointer_seen)
        update_playfield_pointer(state);
    state.game.last_clock = display_clock(state);
    *state.report << "F2Menu closed at tick " << state.game.sim_tick << ".\n";
}

/// Gives an event to the open network box, reports the control it pressed and
/// drops a box that closed. Diplomacy takes the menu it was opened from with it,
/// and Control goes back to the menu.
/// @param[in,out] state the battle whose box is open
/// @param event the event
void take_network_box_input(Setup& state, const MenuEvent& event) {
    auto& box = *state.network_box();
    const auto name = box.take(event);
    if (!name.empty())
        *state.report << box.title() << ' ' << name << " at tick " << state.game.sim_tick << ". "
                      << box.describe() << '\n';
    if (!box.closed())
        return;
    state.network_box_release = event.kind == MenuEvent::Kind::press;
    *state.report << box.title() << " closed at tick " << state.game.sim_tick << ".\n";
    const bool leaves_menu = state.diplomacy && state.pause_menu;
    state.diplomacy.reset();
    state.control.reset();
    if (leaves_menu)
        close_pause_menu(state);
}

/// Gives an event to the open box of a unit type's figures. It has the pointer, the two
/// keys its button answers and the arrows, which leave the view alone. The battle keeps
/// the others.
/// @param[in,out] state the battle whose box is open
/// @param event the event
/// @return whether the box took the event
bool take_unit_info_input(Setup& state, const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    const bool pointer =
        event.kind == Kind::move || event.kind == Kind::press || event.kind == Kind::release;
    const bool key = event.kind == Kind::key &&
                     (event.key == menu_keys::enter || event.key == menu_keys::escape ||
                      event.key == menu_keys::up || event.key == menu_keys::down ||
                      event.key == menu_keys::left || event.key == menu_keys::right);
    if (!pointer && !key)
        return false;
    if (pointer) {
        int32_t x = event.x;
        int32_t y = event.y;
        map_scaled_pointer(state, x, y);
        sample_battle_pointer(state, x, y, event.focused);
    }
    // The key that opened the box has long been let go when one of these is held.
    if (!event.repeat && state.unit_info->take(event)) {
        state.unit_info.reset();
        *state.report << "Unit info closed at tick " << state.game.sim_tick << ".\n";
    }
    return true;
}

/// Takes the release of the press that closed a network box.
/// @return whether the event was that release
bool take_network_box_release(Setup& state, const MenuEvent& event) {
    return event.kind == MenuEvent::Kind::release &&
           std::exchange(state.network_box_release, false);
}

/// Takes back one thing: the console line, the armed order or the selection.
void apply_battle_escape(Setup& state) {
    using Step = oa::ui::engine_settings::EscapeStep;
    const auto tick = state.game.sim_tick;
    switch (oa::ui::engine_settings::escape_step(escape_state(state), false)) {
    case Step::close_panel:
        close_console_line(state);
        break;
    case Step::cancel_order:
        run_battle_key(state, menu_keys::escape);
        *state.report << "Escape cancelled the order at tick " << tick
                      << ", selected local units: " << state.panel_selection.count << ".\n";
        break;
    case Step::clear_selection:
        run_battle_key(state, menu_keys::escape);
        *state.report << "Escape cleared the selection at tick " << tick << ".\n";
        break;
    default:
        break;
    }
}

/// Runs the commands of a key.
///
/// @param[in,out] state the battle
/// @param binding the commands, as the installed key table writes them
/// @param[out] chosen the screen the commands ask the application for
/// @return false for commands the battle leaves alone, or does not take now
bool run_key_commands(Setup& state, std::string_view binding, BattleAction& chosen) {
    // A comma binding runs every command. The monarch key is
    // "SelectUnits Monarch, TrackUnit": the selection, then the camera.
    const auto comma = binding.find(',');
    const auto head = binding.substr(0, comma);
    const auto action = head.substr(0, head.find_first_of(" \t"));
    // Whoever watches a battle nobody plays gives no order, selects nothing
    // and saves nothing.
    if (state.watched && !same_name(binding, "F2Menu") && !same_name(action, "MapBookmarkStore") &&
        !same_name(action, "MapBookmarkRetrieve") && !same_name(action, "IncreaseSpeed") &&
        !same_name(action, "DecreaseSpeed") && !same_name(binding, "TogglePause") &&
        !same_name(binding, "ClearChat") && !same_name(binding, "ToggleDamageBars"))
        return true;
    const bool unit_key = same_name(action, "UnitCommand");
    const bool filter_key =
        same_name(action, "SelectUnits") || same_name(action, "SelectUnitsAdd") ||
        same_name(action, "SelectUnitsOnScreen") || same_name(action, "SelectUnitsOnScreenAdd") ||
        same_name(action, "SelectAllUnitsSelectedType") ||
        same_name(action, "SelectUnitsOnScreenSelectedType");
    const bool numbered_key =
        same_name(action, "CreateSquad") || same_name(action, "RetrieveSquad") ||
        same_name(action, "RetrieveSquadAdd") || same_name(action, "MapBookmarkStore") ||
        same_name(action, "MapBookmarkRetrieve");
    const bool track_key = same_name(action, "TrackUnit") || same_name(action, "TrackUnitReverse");
    // The developer keys run only in developer mode; the console refuses them otherwise.
    const bool family_key =
        same_name(action, "SelfDestruct") || same_name(action, "IncreaseSpeed") ||
        same_name(action, "DecreaseSpeed") || same_name(action, "NetScorecard") ||
        same_name(action, "MoveToNextUnit") || same_name(action, "MoveToLastReport") ||
        same_name(action, "Briefing") || same_name(action, "DiplomacyMenu") ||
        same_name(action, "UnitInfo") || same_name(action, "FullScreenRadar") ||
        same_name(action, "fsr") ||
        (action.size() > 5 && same_name(action.substr(0, 5), "Debug")) ||
        same_name(action, "CopyUnitToClipboard") || same_name(action, "CutUnitToClipboard") ||
        same_name(action, "PasteUnitFromClipboard");
    if (same_name(action, "SaveGame")) {
        chosen = BattleAction::save;
        return true;
    }
    if (same_name(action, "LoadGame")) {
        chosen = BattleAction::load;
        return true;
    }
    if (!((state.battle_controls && same_name(binding, "F2Menu")) || filter_key || numbered_key ||
          track_key || family_key || same_name(binding, "TogglePause") ||
          same_name(binding, "SelectAllUnits") || same_name(binding, "ClearChat") ||
          same_name(binding, "ToggleDamageBars") ||
          (state.panel_root && state.panel_selection.count && unit_key)))
        return false;
    *state.report << "Key command at tick " << state.game.sim_tick << ": " << binding << ".\n";
    set_pointer_modifiers(state, PointerUse::order);
    run_battle_key(state, 0, binding);
    if (state.requested != BattleAction::none)
        chosen = std::exchange(state.requested, BattleAction::none);
    if (unit_key)
        *state.report << binding << " mode " << +state.game.order_mode << '\n';
    return true;
}

/// Lists the hacks with keys of their own that are on in a battle.
std::vector<std::string> hacks_with_keys(const Setup& state) {
    std::vector<std::string> on;
    const auto add = [&](const char* id, bool enabled) {
        if (enabled)
            on.emplace_back(id);
    };
    const auto& view = state.view_rules;
    add("orders.factory-repeat", state.mod_rules.orders.factory_repeat.enabled);
    add("ui.build-tools", view.build_tools.enabled);
    add("ui.click-snap", view.click_snap.enabled);
    add("ui.megamap", view.megamap.enabled);
    add("ui.move-formations", view.move_formations.enabled);
    add("ui.whiteboard", view.whiteboard.enabled);
    return on;
}

/// Finds what a key of the battle does: a key the player pressed through the
/// layout, and one a touch or a pad button asked for by the installed table.
KeyAnswer battle_key_answer(Setup& state, const MenuEvent& event) {
    const bool down = event.kind == MenuEvent::Kind::key;
    if (event.table_key)
        return {.taken = down, .text = std::string(down ? state.keys.find(event.key) : "")};
    // A battle no camera was made for still plays by the installed table.
    if (!state.battle_keys.ready())
        state.battle_keys.use({}, {}, state.keys);
    state.battle_keys.set_hacks(hacks_with_keys(state));
    auto input = chord_event(*state.walk_state.keyboard, event);
    input.kind = oa::ui::key_bindings::InputKind::key;
    input.down = down;
    input.repeat = event.repeat;
    return state.battle_keys.take(input, key_contexts(state));
}

/// Selects this player's next idle builder and centres on it (ui.selection-shortcuts).
/// @param[in,out] state the battle
/// @param buildings buildings that build, not units that do
void select_idle_builder(Setup& state, bool buildings) {
    BattleGesture input(state);
    ui::hud::IdleWalk cycle{};
    cycle.buildings = buildings;
    cycle.context = &state;
    cycle.idle = [](void* owner, const KingdomsUnit& unit) {
        const auto& active = match(owner);
        const auto* order = sim::orders::order_from_slot(active.order_queue, unit.node_list);
        if (order == nullptr)
            return true;
        const std::string_view name =
            ui::console::sim_named_record_at(active.labels, order->kind).name;
        return name == "Standby" || name == "VTOL_Standby";
    };
    auto& after = state.idle_after[buildings ? 1 : 0];
    const auto* unit = ui::hud::select_next_idle(input.desktop, cycle, after);
    if (unit == nullptr)
        return;
    after = unit->slot_index;
    constexpr int32_t glide = 1;
    present::view::render_center_view_on_point(
        state.game, {unit->pos_x, unit->pos_y, unit->pos_z}, glide, state.view_radar
    );
    *state.report << "Idle " << (buildings ? "building" : "builder") << " slot " << unit->slot_index
                  << " at tick " << state.game.sim_tick << ".\n";
}

/// Takes Ctrl+B and Ctrl+F for the idle cycles of ui.selection-shortcuts. With Shift or
/// Alt they stay the game's, as they do without the hack.
/// @param[in,out] state the battle
/// @param event the key
/// @return whether the key was one of them
bool take_idle_key(Setup& state, const MenuEvent& event) {
    constexpr int32_t shift_key = 0x198, control_key = 0x199;
    const bool builders = event.key == 'b' || event.key == 'B';
    const bool buildings = event.key == 'f' || event.key == 'F';
    if (!state.view_hacks.selection_shortcuts.enabled || (!builders && !buildings) ||
        event.kind != MenuEvent::Kind::key || event.table_key || event.repeat)
        return false;
    auto& keys = *state.walk_state.keyboard;
    if (!keys.held(control_key) || keys.held(shift_key) || keys.alt_down())
        return false;
    select_idle_builder(state, buildings);
    return true;
}

/// Takes one key's press, repeat or release in the battle.
/// @param[in,out] state the battle
/// @param event the key
/// @param[out] chosen the screen the key's commands ask the application for
void take_battle_key(Setup& state, const MenuEvent& event, BattleAction& chosen) {
    if (take_idle_key(state, event))
        return;
    const auto answer = battle_key_answer(state, event);
    if (note_placement_keys(state))
        return;
    if (!answer.text.empty() && run_key_commands(state, answer.text, chosen))
        return;
    // A pan has no command of the table's: its press moves the view at once, before the
    // camera's next step scrolls it.
    const bool moved_pan = answer.layout && answer.text.empty();
    if (answer.taken && !moved_pan)
        return;
    auto& game = state.game;
    const auto pans = [&](std::string_view action) {
        return static_cast<int32_t>(battle_key_presses(state, event, action));
    };
    const int32_t dx = pans("camera.pan-right") - pans("camera.pan-left");
    const int32_t dy = pans("camera.pan-down") - pans("camera.pan-up");
    if (dx || dy) {
        if (state.camera)
            state.camera->move_by(dx * scale, dy * scale);
        else
            present::view::render_set_view_or_target(
                game, game.view_x + dx * scale, game.view_y + dy * scale, 0, state.view_radar
            );
    }
}

/// Opens the statistics at once on Escape or a gamepad's B under "Victory" or "Defeat", and
/// pauses a battle there or lets it go on. The statistics wait for a paused battle until one
/// of the two asks for them. No other key answers, and only those two in a network battle: it
/// still stays open until every other machine has this player's last scores.
void take_result_key(Setup& state, const MenuEvent& event) {
    if (pad_menus::goes_back(event)) {
        state.game.link_flags |= OA_KINGDOMS_LINK_LOCAL_LOST;
        return;
    }
    constexpr std::string_view pause = "TogglePause";
    if (state.room || event.kind != MenuEvent::Kind::key || event.repeat)
        return;
    BattleAction unasked = BattleAction::none;
    if (same_name(battle_key_answer(state, event).text, pause))
        (void)run_key_commands(state, pause, unasked);
}

/// Follows the pointer under "Victory" or "Defeat", so that the unit card names what lies
/// under it. A press only brings its place.
void follow_result_pointer(Setup& state, const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::move && event.kind != Kind::press && event.kind != Kind::release)
        return;
    int32_t x = event.x;
    int32_t y = event.y;
    map_scaled_pointer(state, x, y);
    sample_battle_pointer(state, x, y, event.focused);
    const auto& area = battle_screen_area(state);
    state.pointer_on_field = x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
}

/// Returns what the button of a press or a release went down for.
PressRoles& press_of(Setup& state, const MenuEvent& event) {
    const std::size_t button = event.middle ? 3 : event.right ? 2 : 1;
    return state.presses.at(button);
}

/// Runs what the player's layout binds to a mouse button or to the wheel, such as an order.
///
/// @param[in,out] state the battle
/// @param event the event
/// @param[out] chosen the screen the commands ask the application for
/// @return true when the event ran a command, so the pointer does nothing else with it
bool take_pointer_action(Setup& state, const MenuEvent& event, BattleAction& chosen) {
    using Kind = MenuEvent::Kind;
    const bool wheel = event.kind == Kind::wheel;
    if ((!wheel && event.kind != Kind::press && event.kind != Kind::release) || event.made ||
        !state.battle_keys.ready() || state.network_box())
        return false;
    auto input = chord_event(*state.walk_state.keyboard, event);
    input.kind =
        wheel ? oa::ui::key_bindings::InputKind::wheel : oa::ui::key_bindings::InputKind::button;
    if (wheel)
        input.button = 0;
    input.down = event.kind != Kind::release;
    input.clicks = std::max<uint8_t>(event.clicks, event.double_click ? 2 : 1);
    const auto answer = state.battle_keys.take_pointer(input, key_contexts(state));
    // The wheel sets the spacing of a row being laid.
    if (note_placement_keys(state))
        return true;
    if (!answer.taken)
        return false;
    if (!answer.text.empty())
        (void)run_key_commands(state, answer.text, chosen);
    // Its release is not a click of the battlefield's either.
    if (event.kind == Kind::press)
        press_of(state, event) = {.known = true};
    return true;
}

/// Tells what a press is for, and has its release act for the same.
PressRoles roles_of(Setup& state, const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::press && event.kind != Kind::release)
        return {};
    auto roles = press_roles(state, event);
    auto& pressed = press_of(state, event);
    if (event.kind == Kind::press) {
        roles.known = true;
        pressed = roles;
    } else if (pressed.known) {
        roles.field = pressed.field;
        roles.build = pressed.build;
        pressed = {};
    }
    return roles;
}

/// Tells whether a key takes a character out of the open typed line or moves its caret.
///
/// The characters themselves arrive as text events.
bool edits_console_line(const Setup& state, const MenuEvent& event) {
    return console_line_open(state) && event.kind == MenuEvent::Kind::key &&
           (event.key == '\b' || event.key == menu_keys::del || event.key == menu_keys::left ||
            event.key == menu_keys::right || event.key == menu_keys::home ||
            event.key == menu_keys::end);
}

} // namespace

namespace match_calls {

void select_opening_monarch(Setup& state) {
    // Someone who watches a recording has a seat of their own, and no units.
    if (state.monarch_tries == 0 || state.recorded || state.watched)
        return;
    // The second try waits for the first tick, in which a mission's opening script makes
    // its units selectable.
    if (state.monarch_tries == 1 && state.game.sim_tick == 0)
        return;
    --state.monarch_tries;
    // A player quick enough to choose units first keeps them.
    if (state.panel_selection.count == 0) {
        run_battle_key(state, 0, "SelectUnits Monarch");
        if (state.panel_selection.count != 0)
            *state.report << "The battle opens with the monarch selected at tick "
                          << state.game.sim_tick << ".\n";
    }
    if (state.panel_selection.count != 0)
        state.monarch_tries = 0;
}

bool dialog_open(const Setup& state) {
    return state.pause_menu != nullptr || state.aims || state.watch.question != nullptr ||
           state.network_box() != nullptr || state.unit_info != nullptr || console_line_open(state);
}

oa::ui::key_bindings::Contexts key_contexts(const Setup& state) {
    namespace actions = oa::data::input_actions;
    using actions::condition_bit;
    using actions::context_bit;
    oa::ui::key_bindings::Contexts open;
    // The orders and the selection answer while the battle is paused too.
    open.active = context_bit("global") | context_bit("match") |
                  context_bit(state.recorded || state.watched ? "watch" : "play");
    open.text_entry = console_line_open(state);
    if (open.text_entry)
        open.active |= context_bit("chat");
    open.conditions = condition_bit(state.room ? "multiplayer" : "single-player");
    if (state.watched)
        open.conditions |= condition_bit("brain-lab");
    if (state.panel_selection.count)
        open.conditions |= condition_bit("selection");
    // A tool of the placement hacks has keys only while a building is being placed.
    constexpr uint8_t placement = 14;
    if (state.view_rules.build_tools.enabled && state.game.order_mode == placement)
        open.active |= context_bit("placing");
    if (state.commands.state.developer)
        open.conditions |= condition_bit("developer");
    return open;
}

/// Sends one step of the numpad pointer through the shared emitter, as the
/// battle's own pointer events. The place stays on the battle's frame.
void deliver_battle_pointer(Setup& state, const oa::ui::key_bindings::PointerStep& step) {
    namespace keys = oa::ui::key_bindings;
    float canvas_w = 640.F;
    float canvas_h = 480.F;
    if (state.software) {
        canvas_w = static_cast<float>(std::max(1, state.software->frame.width()));
        canvas_h = static_cast<float>(std::max(1, state.software->frame.height()));
    }
    PointerPlace& place = state.battle_keys.pointer_place();
    const float seen_x = static_cast<float>(state.game.mouse_x);
    const float seen_y = static_cast<float>(state.game.mouse_y);
    BattleAction unasked = BattleAction::none;
    keys::emit_pointer_keys_step(
        step,
        place.x,
        place.y,
        place.known,
        place.buttons,
        seen_x,
        seen_y,
        canvas_w,
        canvas_h,
        0,
        0x70ae,
        0,
        false,
        [&](const keys::PointerKeysMotion& motion) {
            MenuEvent event = pointer_event_at(motion.x, motion.y);
            event.kind = MenuEvent::Kind::move;
            apply_battle_input(state, event, unasked);
        },
        [&](const keys::PointerKeysClick& click) {
            MenuEvent event = pointer_event_at(click.x, click.y);
            event.kind = click.down ? MenuEvent::Kind::press : MenuEvent::Kind::release;
            event.right = click.button == keys::pointer_keys_right;
            event.double_click = click.clicks >= 2;
            event.clicks = click.clicks;
            apply_battle_input(state, event, unasked);
        }
    );
}

void tick_battle_keys(Setup& state, uint64_t now_ms) {
    if (!state.battle_keys.ready())
        return;
    // A decided battle takes no keys, so it would not hear one let go either.
    if (dialog_open(state) || result_shown(state)) {
        state.battle_keys.release();
        return;
    }
    const auto answer = state.battle_keys.advance(now_ms, key_contexts(state));
    // No action a layout holds a key for asks the application for a screen.
    BattleAction unasked = BattleAction::none;
    if (!answer.text.empty())
        (void)run_key_commands(state, answer.text, unasked);
    for (const auto& step : state.battle_keys.drain_pointer())
        deliver_battle_pointer(state, step);
    if (const auto pressed = state.battle_keys.take_hud_press()) {
        const int x = pressed->x + pressed->width / 2;
        const int y = pressed->y + pressed->height / 2;
        MenuEvent down;
        down.kind = MenuEvent::Kind::press;
        down.x = x;
        down.y = y;
        down.focused = true;
        down.made = true;
        MenuEvent up = down;
        up.kind = MenuEvent::Kind::release;
        apply_battle_input(state, down, unasked);
        apply_battle_input(state, up, unasked);
    }
}

void end_released_order(Setup& state) {
    constexpr uint8_t normal_order = 1;
    constexpr uint32_t kept_by_shift = 0x40;
    const auto& game = state.game;
    if (game.order_mode == normal_order)
        state.overlay_queued = false;
    if (!(game.command_flags & kept_by_shift) || state.overlay_queued || queue_held(state))
        return;
    const bool armed = game.order_mode != normal_order;
    BattleGesture input(state);
    ui::hud::reset_order(input.desktop);
    if (armed)
        *state.report << "Shift let go ended the order at tick " << game.sim_tick << ".\n";
}

void record_input(const Setup& state, const MenuEvent& event) {
    namespace recorder = oa::kingdoms::session::recorder;
    if (!state.recorder && (!state.room || !state.room->listening()))
        return;
    recorder::InputKind kind{};
    switch (event.kind) {
    case MenuEvent::Kind::move:
        kind = recorder::InputKind::move;
        break;
    case MenuEvent::Kind::press:
        kind = recorder::InputKind::press;
        break;
    case MenuEvent::Kind::release:
        kind = recorder::InputKind::release;
        break;
    case MenuEvent::Kind::key:
        kind = recorder::InputKind::key_down;
        break;
    case MenuEvent::Kind::key_up:
        kind = recorder::InputKind::key_up;
        break;
    case MenuEvent::Kind::pad:
        kind = event.released ? recorder::InputKind::pad_up : recorder::InputKind::pad_down;
        break;
    case MenuEvent::Kind::wheel:
        kind = recorder::InputKind::wheel;
        break;
    case MenuEvent::Kind::text: // a battle takes the keys, not the text they type
    case MenuEvent::Kind::accept_exit:
    case MenuEvent::Kind::decline_exit:
    case MenuEvent::Kind::battle_menu: // the player's own menu, not the battle's input
        return;
    }
    namespace flag = recorder::input_flag;
    const auto mark = [](bool set, uint8_t bit) { return set ? bit : uint8_t{}; };
    const recorder::Input input{
        .kind = kind,
        .flags = static_cast<uint8_t>(
            mark(event.right, flag::right) | mark(event.middle, flag::middle) |
            mark(event.shift, flag::shift) | mark(event.primary, flag::primary) |
            mark(event.double_click, flag::double_click) | mark(event.finger, flag::finger)
        ),
        .scancode = event.scancode,
        .key = event.key,
        .x = event.x,
        .y = event.y,
        .view_x = static_cast<int32_t>(state.game.view_x),
        .view_y = static_cast<int32_t>(state.game.view_y),
        .notches = event.notches
    };
    if (state.recorder)
        state.recorder->input(state.game.sim_tick, input);
    else
        state.room->record_input(input);
}

void apply_battle_input(Setup& state, const MenuEvent& event, BattleAction& chosen) {
    // battle_input() asks this itself. A scripted match comes here directly.
    if (result_shown(state) && !takes_orders(state)) {
        take_result_key(state, event);
        return;
    }
    auto& game = state.game;
    if (event.kind == MenuEvent::Kind::key_up && event.scancode == state.line_key)
        state.line_key = 0;
    // Text arrives on the frame after Enter, once the window is accepting it.
    if (console_line_open(state) && event.kind == MenuEvent::Kind::text) {
        if (state.line_key == 0)
            type_console_line(state, event.text);
        return;
    }
    // The line comes before a camera action the player gave the same key.
    if (edits_console_line(state, event)) {
        state.console_line.menu->handle(event);
        return;
    }
    // The whiteboard's keys are there only once the battle's keys know it is on.
    if (state.whiteboard.enabled)
        state.battle_keys.set_hacks(hacks_with_keys(state));
    if (!console_line_open(state) && take_whiteboard_input(state, event))
        return;
    // A letter reaches the line as text, so its key is not the camera's either.
    const bool typing = console_line_open(state) && event.kind == MenuEvent::Kind::key;
    if (state.unit_info && !typing && take_unit_info_input(state, event))
        return;
    // While the battle HUD has the focus, these keys move it and do not pan
    // or open the console. A layout that moved them does not: the keys do.
    const bool focus_key = event.key == menu_keys::tab || event.key == menu_keys::enter ||
                           event.key == menu_keys::escape || event.key == menu_keys::left ||
                           event.key == menu_keys::right || event.key == menu_keys::up ||
                           event.key == menu_keys::down;
    if (!typing && state.battle_keys.hud_focus() >= 0 && focus_key &&
        (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)) {
        take_battle_key(state, event, chosen);
        return;
    }
    if (take_pointer_action(state, event, chosen))
        return;
    if (!typing && take_camera_input(state, event))
        return;
    if (take_network_box_release(state, event))
        return;
    // An open box takes the pointer and the keys.
    if (state.network_box())
        return take_network_box_input(state, event);
    // Escape always closes the typed line, beside any key a layout adds. Elsewhere it is
    // Back's key until a layout moves that.
    const bool escape = event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape;
    const bool back = console_line_open(state)
                          ? escape || battle_key_presses(state, event, "chat.cancel")
                          : (escape && event.made) || battle_key_presses(state, event, "game.back");
    if (back) {
        if (!event.repeat) {
            if (state.window_edge == oa::ui::engine_settings::WindowEdge::capture)
                state.edge_waiting = true;
            apply_battle_escape(state);
        }
        return;
    }
    if (state.room && state.room->handle_reject_input(event, state.sound_device))
        return;
    if (event.kind == MenuEvent::Kind::battle_menu) {
        if (state.battle_controls)
            run_battle_key(state, 0, "F2Menu");
        return;
    }
    if (console_line_open(state) &&
        (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)) {
        if (!event.repeat && battle_key_presses(state, event, "chat.send"))
            submit_console_line(state);
        return;
    }
    const bool asked = event.made && event.kind == MenuEvent::Kind::key &&
                       event.key == menu_keys::enter && !event.table_key;
    if (!event.repeat && (asked || battle_key_presses(state, event, "chat.open"))) {
        open_console_line(state);
        state.line_key = event.scancode;
        return;
    }
    if (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up) {
        take_battle_key(state, event, chosen);
        if (event.kind == MenuEvent::Kind::key_up)
            end_released_order(state);
        return;
    }
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::move && event.kind != Kind::press && event.kind != Kind::release)
        return;

    // Settles and names the cursor the event leaves on the battle, on every return below.
    struct PointerCursorReport {
        Setup& state;
        const MenuEvent& event;
        oa_ref32 before;

        ~PointerCursorReport() {
            if (on_paused_word(state))
                state.active_cursor = before;
            if (state.pointer_cursor_report)
                *state.report << "Pointer cursor " << shown_cursor(state) << " at " << event.x
                              << ',' << event.y << '\n';
        }
    } pointer_cursor{state, event, state.active_cursor};

    MenuEvent placed = event;
    map_scaled_pointer(state, placed.x, placed.y);
    if (placed.kind == Kind::press && state.swallow_focus_click) {
        state.swallow_focus_click = false;
        state.edge_waiting = false;
        return;
    }
    if (placed.kind == Kind::press)
        state.edge_waiting = false;
    state.field_double_click = false;
    sample_battle_pointer(state, placed.x, placed.y, placed.focused);
    state.pointer_made = event.made;
    const PressRoles roles = roles_of(state, placed);

    // A sticky modifier the click took up is let go once the click has acted.
    struct ClickEnd {
        Setup& state;
        bool ended;

        ~ClickEnd() {
            if (ended)
                state.battle_keys.click_done();
        }
    } click_end{state, event.kind == Kind::release};

    state.pointer_on_field = false;
    const auto& area = battle_screen_area(state);
    constexpr uint32_t captured = 8, radar_drag = 0x20;
    const bool inside =
        placed.x >= area.x1 && placed.x <= area.x2 && placed.y >= area.y1 && placed.y <= area.y2;
    constexpr uint32_t motion = 0x200, left_down = 0x201, left_up = 0x202, right_down = 0x204,
                       right_up = 0x205;
    constexpr uint32_t left = 1, right = 2, control = 8;
    const bool second = roles.field == GameButton::right;
    const auto button = second ? right : left;
    auto held = game.mouse_keys & (left | right);
    game.mouse_msg = motion;
    // A button the layout gives no work here presses nothing on the battlefield.
    const bool idle = event.kind != Kind::move && roles.field == GameButton::none;
    if (event.kind == Kind::press && !idle) {
        game.mouse_msg = second ? right_down : left_down;
        held |= button;
    } else if (event.kind == Kind::release && !idle) {
        game.mouse_msg = second ? right_up : left_up;
        held &= ~button;
    }
    game.mouse_keys = held;
    set_pointer_modifiers(state, PointerUse::order);
    BattleGesture input(state);
    constexpr uint8_t placement = 14;
    if (game.command_flags & radar_drag) {
        if (idle)
            return;
        {
            // The drag moves the view alone. The cursor stays that of an order given there.
            const MapPointer mapped(state);
            pick_field_cursor(state, input);
        }
        pan_battle_radar(state);
        if (event.kind != Kind::move || !held) {
            game.command_flags &= ~radar_drag;
            *state.report << "Radar view at " << game.view_x << ',' << game.view_y << ".\n";
        }
        return;
    }
    state.active_cursor = state.cursors[Setup::normal_cursor];
    if (state.watched) {
        const bool on_radar =
            static_cast<uint8_t>(sim::orders::command_rect_contains(
                battle_radar_area(state.battle_map->blink.panel), placed.x, placed.y
            )) != 0;
        if (!inside && !on_radar)
            return;
        {
            const MapPointer mapped(state);
            pick_field_cursor(state, input);
        }
        state.active_cursor = state.cursors[Setup::normal_cursor];
        if (game.mouse_msg != left_down)
            return;
        if (on_radar) {
            game.command_flags |= radar_drag;
            pan_battle_radar(state);
        } else {
            state.watched_press = game.hover_unit;
        }
        return;
    }
    if (!(game.command_flags & captured)) {
        if (state.build_buttons && game.order_mode != placement &&
            state.panel_selection.count == 1 &&
            state.panel_selection.last_slot == state.build_owner) {
            ui::hud::BattleDisplay display{};
            display.hooks.context = &state;
            display.hooks.selected = [](void* owner) -> uint16_t {
                return match(owner).panel_selection.last_slot;
            };
            display.hooks.play = [](void* owner,
                                    const char* name,
                                    int32_t priority,
                                    int32_t repeat,
                                    int32_t volume) {
                match(owner).named_build.play_build_sound(
                    owner, name, priority, static_cast<uint8_t>(repeat), volume
                );
            };
            const uint32_t latch = 0;
            ui::hud::BuildControls controls{
                input.desktop, latch, state.pieces, state.named_build, display
            };
            MenuEvent build = placed;
            build.right = roles.build == GameButton::right;
            set_pointer_modifiers(state, PointerUse::build_button);
            const bool pressed = (event.kind == Kind::move || roles.build != GameButton::none) &&
                                 state.build_buttons->build_input(build, controls);
            set_pointer_modifiers(state, PointerUse::order);
            if (pressed) {
                if (game.order_mode == placement)
                    *state.report << "Place " << state.definitions.at(game.order_def).unitname
                                  << " from slot " << state.build_owner << '\n';
                return;
            }
        }
        if (factory_control_pointer(state, placed))
            return;
        // The panel's buttons and lamps answer either mouse button.
        if (state.battle_controls && state.panel_selection.count && (!placed.middle || !idle) &&
            battle_unit_input(input, &placed))
            return;
        if (!inside && !static_cast<uint8_t>(sim::orders::command_rect_contains(
                           battle_radar_area(state.battle_map->blink.panel), placed.x, placed.y
                       )))
            return;
    }
    if (idle)
        return;
    const MapPointer mapped(state);
    pick_field_cursor(state, input);
    follow_build_tool(state);
    if (draw_move(input, placed))
        return;
    const video::ClockHooks clock{.seconds = elapsed};
    constexpr uint32_t build_pressed = 0x200, active = 4, over_radar = 1;
    if (roles.jumps && event.kind == Kind::press && (game.command_flags & over_radar)) {
        pan_battle_radar(state);
        *state.report << "Radar view at " << game.view_x << ',' << game.view_y << ".\n";
        return;
    }
    const bool alternate = left_click_orders(state);
    if (game.mouse_msg == right_down && (game.command_flags & active)) {
        // Control with the secondary button belongs to mouse look, wherever FORCE is.
        constexpr int32_t control_key = 0x199;
        const uint32_t look = state.walk_state.keyboard->held(control_key) ? control : 0U;
        if (look != 0 && game.order_mode == 1 && (game.command_flags & 2))
            return;
        const bool placing = game.order_mode == placement;
        if (ui::hud::handle_right_press(
                input.desktop,
                {.flags = (game.mouse_keys & ~control) | look},
                alternate,
                state.cursors
            )) {
            if (placing)
                *state.report << "Placement cancelled.\n";
            else if (!(game.command_flags & radar_drag))
                input.actions.refresh_selection(&input);
            return;
        }
    }
    if (game.mouse_msg == left_down && (game.command_flags & active)) {
        game.command_flags &= ~build_pressed;
        if (click_build_tool(input))
            return;
        constexpr uint32_t accepted_site = 0x80;
        const bool accepted = game.command_flags & accepted_site;
        if (ui::hud::sim_confirm_build(
                input.desktop,
                {.flags = game.mouse_keys},
                alternate,
                state.cursors,
                state.order_queue,
                state.named_build
            )) {
            if (accepted)
                input.report_orders();
            else if (game.order_mode == placement)
                *state.report << "Building site refused.\n";
            return;
        }
    }
    // A double-click on the field, with no order armed and ADD up, selects
    // the hovered unit's type. ADD keeps the one unit. An order or a
    // building site is that click's job.
    state.field_double_click =
        placed.kind == Kind::release && !second && roles.selects_type && !placed.shift &&
        !state.battle_keys.role_held("select.add-modifier", *state.walk_state.keyboard) &&
        game.order_mode == 1;
    ui::hud::render_dispatch_view_input(
        input.desktop, video::video_scale_display_clock(state.display, clock), false, input.dragging
    );
}

} // namespace match_calls

int32_t installed_key_for_command(const LiveBattle& battle, const char* command) {
    if (battle.state == nullptr || command == nullptr || command[0] == '\0')
        return 0;
    const auto want = std::string_view(command);
    const auto& keys = battle.state->keys;
    int32_t prefix = 0;
    for (std::size_t i = 0; i < keys.count; ++i) {
        const auto& row = keys.rows[i];
        const auto stored = std::string_view(row.command);
        if (stored == want)
            return row.code;
        if (prefix != 0 || stored.size() <= want.size() || !stored.starts_with(want))
            continue;
        const char next = stored[want.size()];
        if (next == ' ' || next == ',' || next == ';' || next == '\t')
            prefix = row.code;
    }
    return prefix;
}

void set_battle_modifiers(LiveBattle& battle, bool order_shift, bool select_shift, bool control) {
    if (battle.state == nullptr || battle.state->walk_state.keyboard == nullptr)
        return;
    // 0 and 1 are no armed command. QUEUE shifts an order; ADD shifts a selection.
    const int mode = battle.state->game.order_mode;
    const bool armed = mode != 0 && mode != 1;
    if (armed && order_shift)
        battle.state->overlay_queued = true;
    battle.state->walk_state.keyboard->hold_touch(armed ? order_shift : select_shift, control);
}

oa::ui::touch_hud::RadialAvailability battle_order_availability(const LiveBattle& battle) {
    if (battle.state == nullptr)
        return {};
    Setup& state = *battle.state;
    SelectionAbilities selection{};
    visit_selected(state, [&](const KingdomsUnit& unit) {
        selection.selected = true;
        const KingdomsUnitDef* definition = unit_definition(&state, unit);
        const uint32_t caps = definition != nullptr ? definition->capability_flags : 0U;
        selection.any |= caps;
        selection.every &= caps;
        if (definition != nullptr && definition->cloak_cost > 0.0f)
            selection.cloak = true;
    });
    auto availability =
        oa::ui::touch_hud::radial_availability(selection.selected, &selection, selection_can);
    availability.special = (selection.any & OA_KINGDOMS_CAP_CAN_DGUN) != 0;
    availability.cloak = selection.cloak;
    // The unit's figures open for what is under the pointer, and the radial covers that.
    availability.info = false;
    availability.type = selection.selected;
    return availability;
}

const char* battle_faction_screen(const LiveBattle& battle) {
    if (battle.state == nullptr || battle.state->faction_screen.empty())
        return "";
    return battle.state->faction_screen.c_str();
}

oa::ui::key_bindings::Contexts battle_key_contexts(const LiveBattle& battle) {
    return match_calls::key_contexts(*battle.state);
}

oa::ui::engine_settings::EscapeStep battle_escape_step(const LiveBattle& battle, bool opens_menu) {
    auto& state = *battle.state;
    if (!state.presenting || result_shown(state))
        return oa::ui::engine_settings::EscapeStep::none;
    return oa::ui::engine_settings::escape_step(escape_state(state), opens_menu);
}

void close_battle_menu(LiveBattle& battle, std::vector<std::string>& messages) {
    if (!battle_menu_open(battle))
        return;
    close_pause_menu(*battle.state);
    messages.push_back(battle.report.str());
    battle.report.str({});
}

BattleAction
battle_input(LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages) {
    auto& state = *battle.state;
    if (!state.presenting)
        return BattleAction::none;
    auto action = BattleAction::none;
    if (result_shown(state)) {
        take_result_key(state, event);
        follow_result_pointer(state, event);
        return action;
    }
    record_input(state, event);
    if (state.pause_menu) {
        // A box the menu opened takes every event until it closes.
        if (take_network_box_release(state, event)) {
        } else if (state.network_box())
            take_network_box_input(state, event);
        else if (state.unit_info && state.unit_info->over_menu)
            (void)take_unit_info_input(state, event);
        else if (
            !state.exit_menu && event.kind == MenuEvent::Kind::key && !event.repeat &&
            same_name(battle_key_answer(state, event).text, "UnitInfo")
        )
            (void)run_key_commands(state, "UnitInfo", action);
        else
            action =
                (state.exit_menu ? state.exit_menu : state.pause_menu)->battle_menu_input(event);
        if (action == BattleAction::exit_dialog) {
            state.exit_menu = state.pause_menu->open_exit_menu(
                *state.catalogue.files,
                state.exit_root,
                state.software->frame,
                state.cursors,
                state.active_cursor
            );
            *state.report << "Exit menu at " << state.exit_root.x << ',' << state.exit_root.y
                          << " opened at tick " << state.game.sim_tick << ".\n";
        } else if (action == BattleAction::diplomacy) {
            open_diplomacy(state);
        } else if (action == BattleAction::control) {
            open_control(state);
        } else if (
            action != BattleAction::none && action != BattleAction::options &&
            action != BattleAction::save && action != BattleAction::load &&
            action != BattleAction::information && action != BattleAction::confirm_exit
        ) {
            // Resume, and Cancel in the exit box, go back to the battle.
            close_pause_menu(state);
        }
    } else
        apply_battle_input(state, event, action);
    // A command typed on the console line asks for its screen here.
    if (action == BattleAction::none)
        action = std::exchange(state.requested, BattleAction::none);
    if (!battle.report.view().empty())
        messages.push_back(battle.report.str());
    battle.report.str({});
    return action;
}

} // namespace oa::kingdoms::app
