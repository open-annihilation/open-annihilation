// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/key_bindings/held_keys.hpp"

namespace oa::ui::key_bindings {

std::optional<VirtualKey> physical_key(ControlKey key) noexcept {
    switch (key) {
    case ControlKey::left:
        return VirtualKey::left;
    case ControlKey::up:
        return VirtualKey::up;
    case ControlKey::right:
        return VirtualKey::right;
    case ControlKey::down:
        return VirtualKey::down;
    case ControlKey::space:
        return VirtualKey::space;
    case ControlKey::shift:
        return VirtualKey::shift;
    case ControlKey::control:
        return VirtualKey::control;
    case ControlKey::alt:
        return VirtualKey::alt;
    }
    return std::nullopt;
}

bool control_key_down(int32_t code, AsyncKeyState state, void* context) noexcept {
    switch (code) {
    case static_cast<int32_t>(ControlKey::left):
    case static_cast<int32_t>(ControlKey::up):
    case static_cast<int32_t>(ControlKey::right):
    case static_cast<int32_t>(ControlKey::down):
    case static_cast<int32_t>(ControlKey::space):
    case static_cast<int32_t>(ControlKey::shift):
    case static_cast<int32_t>(ControlKey::control):
    case static_cast<int32_t>(ControlKey::alt):
        break;
    default:
        return false;
    }
    const auto key = physical_key(static_cast<ControlKey>(code));
    return key && state != nullptr && key_is_down(state(context, *key));
}

} // namespace oa::ui::key_bindings
