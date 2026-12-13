// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Issuing a building and seeking a site. Not implemented yet.
inline constexpr std::array<std::string_view, 3> build_sites_not_implemented = {
    "sim_issue_building_build",
    "sim_seek_build_site",
    "sim_gate_building_build",
};

} // namespace oa::kingdoms::sim::orders
