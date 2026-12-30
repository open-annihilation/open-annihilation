// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gui.hpp"

#include <string_view>

namespace oa::kingdoms::ui::screens_campaign {

/// Finds a named control, including controls inside row templates.
inline oa::formats::gui::Widget*
find_control(oa::formats::gui::Widget& parent, std::string_view name) {
    for (auto& child : parent.children) {
        if (child.name.text == name)
            return &child;
        if (auto* nested = find_control(child, name))
            return nested;
    }
    return nullptr;
}

} // namespace oa::kingdoms::ui::screens_campaign
