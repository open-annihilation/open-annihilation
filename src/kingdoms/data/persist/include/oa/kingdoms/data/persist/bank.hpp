// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game bank. The shared bank already stores accounts, fields and
// blobs. Kingdoms names the description every save carries. This unit
// declares no routine.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::data::persist {

/// Description stored in every Kingdoms saved game.
inline constexpr const char* savegame_description = "Kingdoms Saved Game v1";

/// Names the saved-game routines that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::persist
