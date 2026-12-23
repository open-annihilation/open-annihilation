// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which row of a War Room dialogue a row of its list box came from.
#pragma once

#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::ui::screens_multiplayer {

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
