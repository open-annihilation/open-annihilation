// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer-factory construction, tile averages, and a surface extent. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_14.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_construct_renderer_factory",
    "DrawBackend::construct",
    "render_average_tiles",
    "render_round_surface_extent",
    "render_float3_length",
};

} // namespace

std::span<const std::string_view> pending_render_core_14() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
