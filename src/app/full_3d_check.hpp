// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Full 3D's self-check: once per device, the card places a small test scene
// with the turned view's compute placement (card_transform_gpu.hpp), and
// every vertex is held, bit for bit, to where the model runtime's
// rebuild_transforms places it, as 16.16 words and as the turned view's
// floats. A card that places them otherwise, or cannot place them, leaves
// Full 3D for Legacy 3D, whose turned view the processor places.

#include <SDL3/SDL_gpu.h>

#include <cstddef>
#include <string>

namespace oa::app {

/// What the self-check found.
struct Full3dCheck {
    bool passed{};          ///< every vertex was placed as the processor placed it
    std::string failure;    ///< what failed or differed; empty when it passed
    std::size_t vertices{}; ///< the test scene's vertices, placed in each form
    double milliseconds{};  ///< what the check took on the processor's clock
};

/// Runs the self-check on a device.
///
/// @param device a device that takes SPIR-V or MSL compute stages; null fails
/// @param forced_failure fail as a card that places one vertex differently
///     would (--check-full-3d-fallback), after placing the scene
/// @return what it found
[[nodiscard]] Full3dCheck run_full_3d_check(SDL_GPUDevice* device, bool forced_failure);

} // namespace oa::app
