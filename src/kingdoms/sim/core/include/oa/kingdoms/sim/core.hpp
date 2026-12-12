// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared state of a Kingdoms battle. The library is registered. The behaviour is not in it yet.
#pragma once

namespace oa::kingdoms::sim::core {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::sim::core
