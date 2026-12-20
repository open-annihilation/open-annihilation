// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rows of the lists a War Room dialogue fills.
#pragma once

#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include <cstddef>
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

} // namespace oa::kingdoms::ui::screens_multiplayer
