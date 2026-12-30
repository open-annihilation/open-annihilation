// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <optional>

namespace oa::ui::key_bindings {

// Internal frontend control codes recognized by the key-down test. These values
// are message/control codes, not host scancodes.
enum class ControlKey : uint8_t {
    left = 0xF4,
    up = 0xF5,
    right = 0xF6,
    down = 0xF7,
    space = 0x20,
    shift = 0xF9,
    control = 0xFA,
    alt = 0xFB,
};

enum class VirtualKey : uint8_t {
    left = 0x25,
    up = 0x26,
    right = 0x27,
    down = 0x28,
    space = 0x20,
    shift = 0x10,
    control = 0x11,
    alt = 0x12,
};

inline constexpr uint16_t kAsyncKeyDownMask = 0xFFFEU;

/// Reports whether a key-state word shows the key down.
///
/// @param async_state Key-state word: bit 15 while held, bit 0 toggled by
///        presses; every bit except the low toggle bit counts.
/// @return True when any counted bit is set.
[[nodiscard]] constexpr bool key_is_down(uint16_t async_state) noexcept {
    return (async_state & kAsyncKeyDownMask) != 0;
}

/// Maps an internal control code to the virtual key behind it.
///
/// @param key Control code.
/// @return The virtual key, or nullopt for a code without one.
[[nodiscard]] std::optional<VirtualKey> physical_key(ControlKey key) noexcept;

// Key-state bit reporting that a key is held right now.
inline constexpr uint16_t kAsyncKeyHeld = 0x8000U;

// Host keyboard boundary: the key-state word of a virtual key.
using AsyncKeyState = uint16_t (*)(void* context, VirtualKey key);

/// Reports whether the key behind an internal control code is held.
///
/// Only the arrow, space, shift, control and alt codes have a key (not
/// pause, 0xF8); the host is not asked about any other code.
///
/// @param code Internal control code.
/// @param state Host keyboard query; null reports every key up.
/// @param context Value passed to `state`.
/// @return True when the key is down.
[[nodiscard]] bool control_key_down(int32_t code, AsyncKeyState state, void* context) noexcept;

} // namespace oa::ui::key_bindings
