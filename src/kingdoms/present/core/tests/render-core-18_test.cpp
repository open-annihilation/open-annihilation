// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Locked bits, clipped pixels, and the MMX software backend. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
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

void check_render_core_18() {
    const auto names = oa::kingdoms::present::core::pending_render_core_18();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
