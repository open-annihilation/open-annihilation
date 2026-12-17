// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/sim/core.hpp"

namespace oa::kingdoms::app {
namespace {
namespace input = oa::ui::key_bindings;
using input::ControlKey;
using input::VirtualKey;

struct DeviceKey {
    int32_t code{};
    VirtualKey key{};
};

constexpr DeviceKey keys[] = {
    {menu_keys::left, VirtualKey::left},
    {menu_keys::up, VirtualKey::up},
    {menu_keys::right, VirtualKey::right},
    {menu_keys::down, VirtualKey::down},
    {' ', VirtualKey::space},
    {menu_keys::left_ctrl, VirtualKey::control},
    {menu_keys::right_ctrl, VirtualKey::control},
    {menu_keys::left_shift, VirtualKey::shift},
    {menu_keys::right_shift, VirtualKey::shift},
    {menu_keys::left_alt, VirtualKey::alt},
    {menu_keys::right_alt, VirtualKey::alt}
};
} // namespace

bool held_key(int32_t code, input::AsyncKeyState state, void* context) {
    ControlKey control;
    switch (code) {
    case 0x193:
        control = ControlKey::left;
        break;
    case 0x194:
        control = ControlKey::up;
        break;
    case 0x195:
        control = ControlKey::right;
        break;
    case 0x196:
        control = ControlKey::down;
        break;
    case 0x20:
        control = ControlKey::space;
        break;
    case 0x198:
        control = ControlKey::shift;
        break;
    case 0x199:
        control = ControlKey::control;
        break;
    default:
        return false;
    }
    if (!state)
        sim::core::not_implemented("key state");
    return input::control_key_down(static_cast<int32_t>(control), state, context);
}

void BattleKeyboard::update(int32_t keycode, bool down) noexcept {
    static_assert(std::size(keys) == std::tuple_size_v<decltype(pressed)>);
    for (std::size_t i = 0; i < pressed.size(); ++i)
        if (keys[i].code == keycode)
            pressed[i] = down;
}

bool BattleKeyboard::pressed_key(VirtualKey key) const noexcept {
    for (std::size_t i = 0; i < pressed.size(); ++i)
        if (keys[i].key == key && pressed[i])
            return true;
    return false;
}

bool BattleKeyboard::alt_down() const noexcept {
    return pressed_key(VirtualKey::alt);
}

bool BattleKeyboard::held(int32_t code) {
    return held_key(
        code,
        [](void* context, VirtualKey key) -> uint16_t {
            const auto& keyboard = *static_cast<BattleKeyboard*>(context);
            return keyboard.pressed_key(key) ? input::kAsyncKeyHeld : 0;
        },
        this
    );
}
} // namespace oa::kingdoms::app
