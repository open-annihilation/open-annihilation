// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms definition text as the game applies it. The library is registered. The behaviour is not
// in it yet.
#pragma once

namespace oa::kingdoms::data::tdf {

/// Reports that this library is linked into the program.
///
/// @return true while the library is part of the program
[[nodiscard]] bool module_present() noexcept;

} // namespace oa::kingdoms::data::tdf
