// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the player's layout has the held keys and the mouse buttons mean in a
// battle. The battle's own code knows Shift, Control and the left and right
// buttons; it asks here instead of reading those keys and buttons itself.

#include "match_setup.hpp"

#include "match_keys.hpp"
#include "runtime_camera.hpp"

#include "oa/app/shell/battle_camera.hpp"
#include "oa/kingdoms/app/menu_event.hpp"

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::app::match_calls {

namespace {

namespace keys = oa::ui::key_bindings;

// The buttons as chords number them.
constexpr uint8_t left_button = 1, right_button = 2;

/// Returns the button that selects.
uint8_t select_button(const oa::app::BattleCamera& roles) {
    const uint8_t button = roles.role_button("pointer.select");
    return button != 0 ? button : left_button;
}

/// Tells whether a radar shows under the pointer, which gives its buttons other work.
bool over_radar(const Setup& state, int32_t x, int32_t y) {
    if (!state.battle_map || battle_pointer_mapped(state))
        return false;
    return state.battle_map->expanded || on_battle_radar(nullptr, *state.battle_map, x, y) != 0;
}

} // namespace

bool battle_key_presses(Setup& state, const MenuEvent& event, std::string_view action, bool alone) {
    if (event.kind != MenuEvent::Kind::key || event.table_key)
        return false;
    // A battle no camera was made for still plays by the installed table.
    if (!state.battle_keys.ready())
        state.battle_keys.use({}, {}, state.keys);
    auto input = chord_event(*state.walk_state.keyboard, event);
    input.kind = keys::InputKind::key;
    input.button = 0;
    input.down = true;
    if (alone)
        input.modifiers = 0;
    return state.battle_keys.presses(action, input, key_contexts(state));
}

bool queue_held(const Setup& state) {
    const auto* keyboard = state.walk_state.keyboard;
    return keyboard != nullptr && state.battle_keys.role_held("order.queue-modifier", *keyboard);
}

void set_pointer_modifiers(Setup& state, PointerUse use) {
    constexpr uint32_t shift = 4, control = 8;
    const auto& keyboard = *state.walk_state.keyboard;
    const auto held = [&](std::string_view role) {
        return state.battle_keys.role_held(role, keyboard);
    };
    // Control of a build button and of a selection is that key itself: only an order has FORCE.
    const bool control_key =
        keyboard.touch_control() || (keyboard.modifiers() & keys::Modifier::ctrl) != 0;
    bool shifted = false;
    bool controlled = control_key;
    switch (use) {
    case PointerUse::order:
        shifted = held("order.queue-modifier");
        controlled = held("order.force-modifier");
        break;
    case PointerUse::selection:
        shifted = held("select.add-modifier");
        break;
    case PointerUse::build_button:
        shifted = held("build.queue-modifier");
        break;
    }
    state.game.mouse_keys = (state.game.mouse_keys & ~(shift | control)) | (shifted ? shift : 0U) |
                            (controlled ? control : 0U);
}

bool left_click_orders(const Setup& state) {
    if (state.options.use_left_click == 0)
        return false;
    if (!state.camera || state.pointer_made)
        return true;
    // A layout may give orders another button than the one that selects. Each
    // then does its own work, as in the right-click interface.
    const auto& roles = state.camera->roles();
    const uint8_t command = roles.role_button("pointer.command");
    return command == 0 || command == select_button(roles);
}

PressRoles press_roles(Setup& state, const MenuEvent& event) {
    PressRoles made{
        .field = event.right ? GameButton::right : GameButton::left,
        .build = event.right ? GameButton::right : GameButton::left,
        .selects_type = event.double_click && !event.right
    };
    if (!state.camera || event.made) {
        if (event.middle)
            made = {};
        return made;
    }
    const auto& roles = state.camera->roles();
    auto input = chord_event(*state.walk_state.keyboard, event);
    const uint8_t button = input.button;
    const auto held = static_cast<uint8_t>(input.modifiers | state.battle_keys.click_sticky());

    const uint8_t select = select_button(roles);
    const uint8_t command = roles.role_button("pointer.command");
    // Where one button selects and commands, the other of the two main ones takes back.
    const uint8_t other = select == left_button ? right_button : left_button;
    if (button == select)
        made.field = GameButton::left;
    else
        made.field = button == (command != 0 && command != select ? command : other)
                         ? GameButton::right
                         : GameButton::none;

    const uint8_t clicks = std::max<uint8_t>(event.clicks, event.double_click ? 2 : 1);
    const int add = roles.role_press("build.add", button, held, clicks);
    const int remove = roles.role_press("build.remove", button, held, clicks);
    if (std::max(add, remove) < 0)
        made.build = GameButton::none;
    else
        made.build = add >= remove ? GameButton::left : GameButton::right;

    // Only a second click is a double one: the third of three selects no type.
    made.selects_type = (event.double_click || clicks == 1) &&
                        roles.role_press("pointer.select-type", button, held, clicks) >= 0;

    constexpr uint8_t normal_order = 1;
    if (state.game.order_mode != normal_order || !over_radar(state, event.x, event.y))
        return made;
    // With no order armed, one of the game's buttons drags the radar's view and the
    // other gives an order there.
    const GameButton view = left_click_orders(state) ? GameButton::right : GameButton::left;
    switch (roles.minimap_role(button, held)) {
    case oa::app::MinimapRole::jump:
        made.jumps = true;
        [[fallthrough]];
    case oa::app::MinimapRole::scroll:
        made.field = view;
        break;
    case oa::app::MinimapRole::none:
        if (made.field == view)
            made.field = GameButton::none;
        break;
    }
    return made;
}

} // namespace oa::kingdoms::app::match_calls

namespace oa::kingdoms::app {

bool battle_key_presses(
    LiveBattle& battle, const MenuEvent& event, std::string_view action, bool alone
) {
    return match_calls::battle_key_presses(*battle.state, event, action, alone);
}

} // namespace oa::kingdoms::app
