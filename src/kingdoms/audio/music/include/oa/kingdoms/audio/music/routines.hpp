// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms menu and battle music. No routine of this unit is declared.
// The music options page belongs to the front end. The definition-text
// cursor is the shared reader's cursor.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::audio::music {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::audio::music
