// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/audio/game_audio.hpp"

namespace oa::audio::game_audio {
/// Looks up a key in a match's packed sound table.
/// @param keys populated rows in registration order
/// @param name sound name compared without regard to case
/// @return the first matching index or missing_sound
[[nodiscard]] SoundIndex
find_sound_key(std::span<const char[stored_name_bytes]> keys, std::string_view name) noexcept;

} // namespace oa::audio::game_audio
