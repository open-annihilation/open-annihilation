// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms campaign data: missions and the order they are offered. The library is registered. The
// behaviour is not in it yet.
#pragma once

namespace oa::kingdoms::data::campaign {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::data::campaign
