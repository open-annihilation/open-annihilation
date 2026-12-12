// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room login, registration and the shell around them. The library is registered. The behaviour
// is not in it yet.
#pragma once

namespace oa::boneyards::kingdoms_ui_screens_by_shell {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::boneyards::kingdoms_ui_screens_by_shell
