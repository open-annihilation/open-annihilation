// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mouse, keyboard and commands in a Kingdoms battle. The library is registered. The behaviour is
// not in it yet.
#pragma once

namespace oa::kingdoms::ui::input {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::ui::input
