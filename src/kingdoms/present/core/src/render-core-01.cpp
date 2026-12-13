// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A span row and an image block; the unit's other picture draws are engine code this library does not link yet. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_01.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_blit_span_row",
    "render_blit_image_block",
};

} // namespace

std::span<const std::string_view> pending_render_core_01() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
