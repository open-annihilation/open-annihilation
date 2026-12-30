// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The values a model's picture and its shadow are laid out by, the same in the
// processor's drawing and in the card's.
#pragma once

#include <cstdint>

namespace oa::present::scene {

/// Ground silhouettes are drawn this far right of the model, map pixels.
inline constexpr int32_t shadow_offset_x = 5;

/// A vertex's depth is its height plus this base, and plus the digger's
/// bias for a digger (MeshDraw::digger).
inline constexpr int32_t model_depth_base = 0x32;
inline constexpr int32_t digger_depth_bias = 0x4b;
/// Diggers are clipped below this depth.
inline constexpr uint8_t digger_clip_depth = 0x7d;

/// Shade row of an unlit vertex.
inline constexpr int32_t unlit_shade = 0xf;

} // namespace oa::present::scene
