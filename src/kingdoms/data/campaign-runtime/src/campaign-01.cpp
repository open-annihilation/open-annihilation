// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The campaign while a mission is played. No routine of this unit is named.

#include "oa/kingdoms/data/campaign_runtime.hpp"

namespace oa::kingdoms::data::campaign_runtime::instance {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::data::campaign_runtime::instance
