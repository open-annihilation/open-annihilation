// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which button holds each pointer role for the bindings in use. The match asks
// here instead of naming the left, right or middle button. The battle camera
// keeps the roles' chords and the stock ones that stand in for them
// (oa/app/shell/battle_camera.hpp); this file asks it in SDL's numbering of
// the buttons.
#include "oa/app/runtime.hpp"

#include "device_state.hpp"
#include "ta_camera_adapter.hpp"

#include "oa/sim/gameplay_input/order_cursor.hpp"
#include "oa/ui/key_bindings/chord.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <string_view>

namespace oa::app {

namespace keys = oa::ui::key_bindings;
namespace input = oa::sim::gameplay_input;

namespace {

constexpr uint8_t kButtonLeft = static_cast<uint8_t>(SDL_BUTTON_LEFT);
constexpr uint8_t kButtonRight = static_cast<uint8_t>(SDL_BUTTON_RIGHT);

} // namespace

void Runtime::rebuild_pointer_roles(
    const keys::Resolved& resolved, const keys::Platform& platform
) {
    camera_->use_layout(resolved, platform);
}

bool Runtime::pointer_interface_is_left_click() const {
    const int32_t face =
        match_ != nullptr ? match_->state().game.interface_type : preferences_.interface_type;
    return face == input::interface_left_click;
}

const BattleCamera& Runtime::role_camera() const {
    // The stock chords follow the match's interface type, which a saved game
    // or a recording may bring with it.
    camera_->state().settings.left_click_orders = pointer_interface_is_left_click();
    return *camera_;
}

uint8_t Runtime::pointer_role_button(std::string_view action) const {
    return TaCamera::renumber(role_camera().role_button(action));
}

uint8_t Runtime::match_select_button() const {
    const uint8_t select = pointer_role_button("pointer.select");
    return select != 0 ? select : kButtonLeft;
}

uint8_t Runtime::match_command_button() const {
    const uint8_t select = match_select_button();
    const uint8_t command = pointer_role_button("pointer.command");
    if (command != 0 && command != select)
        return command;
    // The left-click scheme gives select and command the same button. The
    // other button is the one mouse look holds, which is the press the
    // right-hand path takes today.
    const uint8_t look = pointer_role_button("pointer.mouse-look");
    if (look != 0 && look != select)
        return look;
    return select == kButtonLeft ? kButtonRight : kButtonLeft;
}

MinimapRole Runtime::minimap_role(uint8_t button, uint8_t modifiers) const {
    return role_camera().minimap_role(TaCamera::renumber(button), modifiers);
}

uint8_t Runtime::pointer_modifier_bits() const {
    uint8_t bits = 0;
    const auto value = static_cast<uint32_t>(device_state::modifiers_held());
    if ((value & SDL_KMOD_CTRL) != 0)
        bits = static_cast<uint8_t>(bits | keys::ctrl);
    if ((value & SDL_KMOD_SHIFT) != 0 || shift_held_by_check_)
        bits = static_cast<uint8_t>(bits | keys::shift);
    if ((value & SDL_KMOD_ALT) != 0)
        bits = static_cast<uint8_t>(bits | keys::alt);
    if ((value & SDL_KMOD_GUI) != 0)
        bits = static_cast<uint8_t>(bits | keys::meta);
    const auto key_down = [](SDL_Scancode code) { return device_state::key_held(code); };
    if (key_down(SDL_SCANCODE_LSHIFT) || key_down(SDL_SCANCODE_RSHIFT) || shift_held_by_check_)
        bits = static_cast<uint8_t>(bits | keys::shift);
    if (key_down(SDL_SCANCODE_LCTRL) || key_down(SDL_SCANCODE_RCTRL))
        bits = static_cast<uint8_t>(bits | keys::ctrl);
    if (key_down(SDL_SCANCODE_LALT) || key_down(SDL_SCANCODE_RALT))
        bits = static_cast<uint8_t>(bits | keys::alt);
    if (key_down(SDL_SCANCODE_LGUI) || key_down(SDL_SCANCODE_RGUI))
        bits = static_cast<uint8_t>(bits | keys::meta);
    return bits;
}

bool Runtime::pointer_role_modifiers_held(std::string_view action, uint8_t modifiers) const {
    return role_camera().role_modifiers_held(action, modifiers);
}

} // namespace oa::app
