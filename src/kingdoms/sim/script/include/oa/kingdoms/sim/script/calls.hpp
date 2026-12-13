// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A clamped turn, and two call-in names. One routine is named and is not implemented.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::calls {

/// One script name, and the weapon slot as its second value.
inline constexpr const char* query_weapon_name = "QueryWeapon";

/// One script name, and the weapon slot as its second value.
inline constexpr const char* aim_from_name = "AimFrom";

/// Occupy code an air unit stores.
inline constexpr int32_t air_occupy_code = 5;

/// Names of this group that have no body yet.
///
/// @return those names
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::script::calls
