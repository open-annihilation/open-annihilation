// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms screen widgets.
#pragma once

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/chat_popup.hpp"
#include "oa/kingdoms/ui/gui/controls.hpp"
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/kingdoms/ui/gui/dialog.hpp"
#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/gui_host.hpp"
#include "oa/kingdoms/ui/gui/gui_services.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/progress_group.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/gui/text_ticker.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <cstdio>
#include <cstdlib>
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

} // namespace oa::kingdoms::ui::gui
