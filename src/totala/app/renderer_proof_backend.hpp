// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "renderer_proof_gpu.hpp"
#include "renderer_live_camera.hpp"

#include <array>
#include <span>

namespace oa::app::renderer_proof {

/// Prepared proof geometry and material; these are draw inputs, not game records.
struct Frame {
    std::span<const renderer_proof_gpu::Vertex> vertices{};
    std::span<const uint8_t> texture{};
    uint32_t texture_width{};
    uint32_t texture_height{};
    uint32_t width{};
    uint32_t height{};
};

/// Draws the frame with a CPU depth buffer at the requested camera angle.
/// @param frame world triangles and their texture
/// @param camera live projection, null for classic
/// @param[out] pixels packed RGBA pixels
/// @param[out] error reason for a failed draw
/// @param tints what each vertex multiplies red, green and blue by, and how much
///     of it covers what the triangles before drew; none for all of them 1
/// @param depth_only the cover at which a triangle keeps its depth and changes
///     no colour, as on the card; any other below 1 keeps no depth
/// @return success or failed for invalid inputs
renderer_proof_gpu::Result draw_depth(
    const Frame& frame,
    const renderer_live_camera::Matrix* camera,
    std::vector<uint8_t>& pixels,
    std::string& error,
    std::span<const std::array<float, 4>> tints = {},
    float depth_only = 0
);

/// The narrow proof seam; the production world renderer contract remains provisional.
struct RendererHooks {
    void* context{};
    const char* name{}; ///< stable built-in renderer name
    bool accelerated{};
    /// Renders a frame into RGBA bytes; null means unavailable.
    ///
    /// @param context implementation-owned state; null for stateless implementations
    /// @param frame prepared geometry and texture
    /// @param[out] pixels rendered RGBA bytes
    /// @param[out] error reason for unavailable or failed rendering
    /// @return success, unavailable or failed
    renderer_proof_gpu::Result (*draw)(
        void* context, const Frame& frame, std::vector<uint8_t>& pixels, std::string& error
    ){};
};

/// Returns the built-in CPU depth reference and experimental Metal renderer.
///
/// @return tables with process-lifetime names and stateless callbacks
[[nodiscard]] std::span<const RendererHooks> renderers() noexcept;

} // namespace oa::app::renderer_proof
