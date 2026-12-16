// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Three basis columns and an origin, each in X, Y, Z order.
#pragma once

#include <array>

namespace oa::kingdoms::present::core {

using ModelBasis = std::array<float, 12>;

/// Starts a transform with unit axes and a zero origin.
/// @param[out] basis all twelve components are written
inline void render_write_identity_matrix(ModelBasis& basis) noexcept {
    basis = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
}

} // namespace oa::kingdoms::present::core
