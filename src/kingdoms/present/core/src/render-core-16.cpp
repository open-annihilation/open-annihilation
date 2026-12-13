// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The software backend's draw state and 16-bit colour. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_16.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "SoftwareBackend::set_state",
    "SoftwareBackend::set_color16",
};

} // namespace

std::span<const std::string_view> pending_render_core_16() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
