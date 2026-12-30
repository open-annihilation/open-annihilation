// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loading status and the participants of a game.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"

#include <string_view>

namespace oa::kingdoms::ui::screens_campaign {

/// Refreshes the loading panel from the active match and its current loading stages.
///
/// @param[in,out] root loading panel with its named controls
/// @param map displayed map name
/// @param game current mission, seats, download and setup percentages
/// @param stages current percentages for the other loading stages
/// @param session resolves mission_kind and localized text via lookup. For a network
///        game, load_mark reads the mark through each ready seat's player_info, and
///        waiting_name identifies a player delaying the unit list, or returns null.
void fill_loading(
    oa::formats::gui::Widget& root,
    std::string_view map,
    KingdomsGame& game,
    const frontend::LoadStageMarks& stages,
    const frontend::DialogHooks& session
);

} // namespace oa::kingdoms::ui::screens_campaign
