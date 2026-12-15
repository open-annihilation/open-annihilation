// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer setup, texture sizing and box filtering.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/kingdoms/core/ui.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

struct HandlerDrawHooks;

/// Lists the renderer setup routines still waiting for a body.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_14() noexcept;

/// Binds the platform's renderer factory to its mode tables.
struct RendererFactoryHooks {
    void* context{};
    /// Sets the object's calls, clears the mask, tables and limit and starts before
    /// the first mode. Returns that same object. Required on successful allocation.
    KingdomsRendererFactory* (*initialize)(void*, KingdomsRendererFactory&){};
};

/// Allocates a renderer factory from the startup owner's free records.
/// @param[in,out] free_records storage remaining after taking one factory on success
/// @param hooks platform initialization for the new factory
/// @return the initialized factory, or null when no storage is available
[[nodiscard]] KingdomsRendererFactory* render_construct_renderer_factory(
    std::span<KingdomsRendererFactory>& free_records, const RendererFactoryHooks& hooks
);

/// Initializes the state common to all renderers.
struct DrawBackend {
    /// Installs the base drawing operations and clears the initial draw state.
    /// @param[in,out] draw renderer prefix, retaining the last two stored words
    /// @param calls reference to the base drawing operations
    /// @return the same prefix
    [[nodiscard]] static KingdomsDrawPrefix*
    construct(KingdomsDrawPrefix& draw, oa_ref32 calls) noexcept;
};

/// Averages whole tiles into a smaller texture, truncating each channel separately.
/// @param format pixel encoding, 1 for RGB565, 2 for RGB555, 3 for ARGB4444 or 4 for RGB332
/// @param source_width pixels per tightly packed input row
/// @param source_height input rows
/// @param source first input pixel, low byte first for two-byte pixels
/// @param width output columns, positive and at most source_width
/// @param height output rows, positive and at most source_height
/// @param pitch signed byte distance between successive output rows
/// @param[out] destination first output pixel, with room for every row
/// @quirk Partial tiles at the right and bottom are discarded. RGB555 drops the top bit.
void render_average_tiles(
    int32_t format,
    int32_t source_width,
    int32_t source_height,
    const uint8_t* source,
    int32_t width,
    int32_t height,
    int32_t pitch,
    uint8_t* destination
) noexcept;

/// Fits a surface to the active renderer's size and aspect limits.
/// @param draw required holder, acquire, query_value and leave operations
/// @param width requested width in pixels
/// @param height requested height in pixels
/// @param[out] width_out adjusted width in pixels
/// @param[out] height_out adjusted height in pixels
/// @quirk The aspect limit uses integer division and can raise a side past its maximum.
void render_round_surface_extent(
    const HandlerDrawHooks& draw,
    int32_t width,
    int32_t height,
    int32_t& width_out,
    int32_t& height_out
);

/// Measures a renderer vector, adding the squared components in x, y, z order.
/// @param vector three single-precision components
/// @return length in the same units, with the sums and square root rounded to double
[[nodiscard]] double render_float3_length(base::geometry::Vec3f vector) noexcept;

} // namespace oa::kingdoms::present::core
