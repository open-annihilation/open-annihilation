// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// What a status list on a console screen says, for the tests that read one.
#include "console_state.hpp"

#include "oa/boneyards/console/status_widget.hpp"
#include "oa/boneyards/screens/lobby_widgets.hpp"

#include <cstdint>
#include <string>

namespace oa::boneyards::console {

/// Reads one row of a status list.
///
/// @param list the list
/// @param index the row, from 0
/// @return the row's words, empty for a row that has none
inline const char* status_text(screens::ByListBox* list, int32_t index) {
    auto* row = reinterpret_cast<screens::ByTextRow*>(list_box_item(&list->list, index));
    if (row == nullptr || row->label == nullptr)
        return "";
    return row->label->ops->state_text(row->label, -1);
}

/// Reads every row of a status list.
///
/// @param widget the console that shows the list
/// @param list the list
/// @return the rows' words, one row to a line
inline std::string lines_of(StatusWidget* widget, screens::ByListBox* list) {
    ScopedServices scope(widget);
    std::string text;
    for (int32_t i = 0; i < list->list.count; ++i) {
        if (i != 0)
            text.push_back('\n');
        text += status_text(list, i);
    }
    return text;
}

} // namespace oa::boneyards::console
