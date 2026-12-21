// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rows of the lists a War Room dialogue fills.
#pragma once

#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace oa::kingdoms::ui::screens_multiplayer {

/// Returns the player's wording of an English text.
using Wording = std::function<std::string(const std::string&)>;

/// Puts a dialogue's rows in its list box, in place of the rows it has.
///
/// The view stays at its first row unless the list follows its newest one and
/// its end was in view.
///
/// @param[in,out] root the panel
/// @param place the list box's place in the panel
/// @param list the rows
/// @param wording the player's language
/// @param session the faces, text widths and pictures the rows are measured by
void fill_list(
    formats::gui::Widget& root,
    std::size_t place,
    const DialogueList& list,
    const Wording& wording,
    const Session& session
);

/// Finds the dialogue's row that a row of its list box came from.
///
/// Wrapped words fill as many rows of the box as they need. Every other row
/// fills one.
///
/// @param box the list box
/// @param list the rows it was filled with
/// @param line the row of the box, from 0
/// @param wording the player's language
/// @param session the faces and text widths the rows are measured by
/// @return the row, from 0; -1 for none
[[nodiscard]] int32_t dialogue_row_at(
    const formats::gui::Widget& box,
    const DialogueList& list,
    int32_t line,
    const Wording& wording,
    const Session& session
);

} // namespace oa::kingdoms::ui::screens_multiplayer
