// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The keys that end a film, in both games.
#pragma once

#include <SDL3/SDL_keycode.h>

#include <cstdint>

namespace oa::media {

/// Tells whether a key types a character, and so ends a film: every key with
/// a character of its own but Delete, with Escape, Enter, Tab and Backspace,
/// and the keypad's, whose digits and point type only while Num Lock is on.
/// The modifiers held are the caller's to judge.
///
/// @param key The key's SDL code.
/// @param num_lock Num Lock is on.
/// @return true when it types one.
[[nodiscard]] constexpr bool types_a_character(uint32_t key, bool num_lock) noexcept {
    switch (key) {
    case SDLK_UNKNOWN:
    case SDLK_DELETE:
        return false;
    case SDLK_KP_ENTER:
    case SDLK_KP_DIVIDE:
    case SDLK_KP_MULTIPLY:
    case SDLK_KP_MINUS:
    case SDLK_KP_PLUS:
        return true;
    case SDLK_KP_0:
    case SDLK_KP_1:
    case SDLK_KP_2:
    case SDLK_KP_3:
    case SDLK_KP_4:
    case SDLK_KP_5:
    case SDLK_KP_6:
    case SDLK_KP_7:
    case SDLK_KP_8:
    case SDLK_KP_9:
    case SDLK_KP_PERIOD:
        return num_lock;
    default: {
        // The keys without a character have codes above the last one, and
        // surrogates are no characters.
        constexpr uint32_t last_character = 0x10ffff;
        const bool surrogate = key >= 0xd800 && key <= 0xdfff;
        return key <= last_character && !surrogate;
    }
    }
}

} // namespace oa::media
