// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Locked bits, clipped pixels, and the MMX software backend. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_18.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "SoftwareBackend::lock_bits",
    "render_copy_clipped_pixels",
    "render_restore_clipped_pixels",
    "render_copy_masked_pixels",
    "render_lock_or_cached_bits",
    "render_unlock_surface_if_flag",
    "SoftwareBackend::lock_frame",
    "SoftwareBackend::unlock_frame",
    "SoftwareMmxBackend::construct",
    "SoftwareMmxBackend::clear",
    "SoftwareMmxBackend::copy_rows",
    "SoftwareMmxBackend::convert_rows",
    "render_init_texture_metrics",
};

} // namespace

std::span<const std::string_view> pending_render_core_18() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
