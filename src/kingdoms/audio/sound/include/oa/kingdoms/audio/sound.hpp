// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound effects and speech in Kingdoms. The library is registered. The behaviour is not in it yet.
#pragma once

namespace oa::kingdoms::audio::sound {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::audio::sound
