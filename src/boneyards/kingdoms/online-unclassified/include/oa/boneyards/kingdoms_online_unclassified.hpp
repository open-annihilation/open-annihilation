// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms online play that has no screen of its own yet. The library is registered. The behaviour
// is not in it yet.
#pragma once

namespace oa::boneyards::kingdoms_online_unclassified {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::boneyards::kingdoms_online_unclassified
