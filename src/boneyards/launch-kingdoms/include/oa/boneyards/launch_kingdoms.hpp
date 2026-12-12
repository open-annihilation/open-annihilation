// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a Kingdoms online session from the War Room. The library is registered. The behaviour is
// not in it yet.
#pragma once

namespace oa::boneyards::launch_kingdoms {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::boneyards::launch_kingdoms
