// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Blending and colour keys for software picture draws.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists the software picture state routines still awaiting implementation.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_16() noexcept;

/// Changes the drawing state shared by indexed and truecolour pictures.
struct SoftwareBackend {
    KingdomsSoftwareBackend& record;

    /// Selects blending or toggles colour keying independently of blending.
    /// Other codes leave the drawing state unchanged.
    /// @param state 4 for copy, 5 for average, 6 for weighted blend, 7 to ignore keys or 8 to use them
    void set_state(int32_t state) noexcept;

    /// Sets the transparent sample without changing whether keying is enabled.
    /// @param rgb packed RGB colour with red in bits 16 to 23, green in 8 to 15 and blue in 0 to 7
    void set_color16(uint32_t rgb) noexcept;

    /// Sets the transparent palette index without changing whether keying is enabled.
    /// @param index palette index in the low byte
    void set_color8(uint32_t index) noexcept;
};

} // namespace oa::kingdoms::present::core
