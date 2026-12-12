// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Enhanced Kingdoms graphics through the same lookup as the other game. The library is registered.
// The behaviour is not in it yet.
#pragma once

namespace oa::kingdoms::present::live {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::present::live
