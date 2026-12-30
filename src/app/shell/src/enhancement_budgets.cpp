// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/enhancement_budgets.hpp"

#include "oa/present/materials.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::app {

uint64_t graphics_pack_budget(uint64_t physical_memory) noexcept {
    constexpr uint64_t most = oa::present::materials::max_installed_bytes;
    return physical_memory == 0 ? most : std::min(physical_memory / graphics_pack_share, most);
}

} // namespace oa::app
