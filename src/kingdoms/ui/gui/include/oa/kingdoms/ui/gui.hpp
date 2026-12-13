// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms screen widgets. Named routines have no body yet.
#pragma once

#include "oa/kingdoms/ui/gui/widget_draw.hpp"
#include "oa/kingdoms/ui/gui/text_ticker.hpp"
#include "oa/kingdoms/ui/gui/chat_popup.hpp"
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/ui/gui/controls.hpp"
#include "oa/kingdoms/ui/gui/item_page_state.hpp"
#include "oa/kingdoms/ui/gui/child_visibility.hpp"

#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

/// Parameters this module passes into shared screen-widget code.
///
/// Shared toolkit routines still need Kingdoms records. This module passes none.
[[nodiscard]] inline std::span<const std::string_view> supplied_parameters() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
