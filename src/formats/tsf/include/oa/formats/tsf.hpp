// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Layered pictures for Kingdoms menu backgrounds and icons. The library is registered. The
// behaviour is not in it yet.
#pragma once

namespace oa::formats::tsf {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::formats::tsf
