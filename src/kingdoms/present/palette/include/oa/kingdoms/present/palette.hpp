// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The colours a Kingdoms frame is drawn in. The library is registered. The behaviour is not in it
// yet.
#pragma once

namespace oa::kingdoms::present::palette {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::present::palette
