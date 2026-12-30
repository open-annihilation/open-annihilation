// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recognising Classic Kingdoms, the brain made with this build.
#pragma once

#include "oa/app/brain_package/shipped_brain.hpp"

#include <string_view>

namespace oa::kingdoms::app {

/// Classic Kingdoms, as it travels beside the game: the brain whose files are
/// this build's `brains/classic-kingdoms`. Only it draws the match's stream.
[[nodiscard]] const oa::app::ShippedBrain& shipped_classic_kingdoms() noexcept;

/// The fingerprint of this build's `brains/classic-kingdoms`
/// (oa::sim::brains::classic_fingerprint). Empty when the build had no such
/// folder, and then no package is Classic Kingdoms.
[[nodiscard]] std::string_view classic_kingdoms_print() noexcept;

} // namespace oa::kingdoms::app
