// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/kit/layout.hpp"

#include <string>

namespace oa::ui::oa_layer::room {

/// Adds the bar and its percentage for automation.
void add_progress(
    kit::DisplayList& list, kit::Rect rect, int32_t done, kit::ControlId id, std::string name
);

/// Adds a fitted line and its full text for automation.
void add_line(
    kit::DisplayList& list,
    kit::Rect rect,
    const std::string& line,
    const std::string& drawn,
    kit::Colour colour,
    kit::ControlId id,
    std::string name
);

} // namespace oa::ui::oa_layer::room
