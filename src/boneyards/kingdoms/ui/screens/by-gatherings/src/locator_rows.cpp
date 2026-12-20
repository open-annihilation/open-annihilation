// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lines the locator window shows for an answer. A player or a battle in
// the Darien Crusades is told apart by its area.
#include "locator_rows.hpp"

#include <cstdio>

namespace oa::boneyards::kingdoms_ui_screens_by_gatherings {
namespace {

/// Set in the id of every area of the Darien Crusades.
constexpr uint32_t kCrusadesArea = 0x2000;

/// Game type of a Darien Crusades battle.
constexpr int32_t kCrusadesBattle = 5;

constexpr const char* kQuickAccess = "Right click for quick access.";

/// Adds one line.
///
/// @param[in,out] locator the search
/// @param label the words before the text
/// @param text a name from the answer, "" for none
/// @param after the words after the text
void add_line(
    screens::Locator* locator, const char* label, const char* text = "", const char* after = ""
) {
    if (auto* row = screens::locator_add_row(locator); row != nullptr)
        std::snprintf(row->detail, sizeof row->detail, "%s%s%s", label, text, after);
}

} // namespace

void add_player_rows(screens::Locator* locator, const LocateReport* report) {
    const auto status = static_cast<LocateStatus>(report->status);
    if (status == LocateStatus::logged_out) {
        add_line(locator, "Unable to find user: ", report->user_name, ".");
        return;
    }
    const bool crusades = (report->area_id & kCrusadesArea) != 0;
    add_line(locator, report->user_name);
    switch (status) {
    case LocateStatus::chatting:
        add_line(
            locator,
            crusades ? "This person is in the Darien Crusades." : "This person is chatting."
        );
        add_line(locator, "Area: ", report->area_name);
        add_line(locator, "Gathering: ", report->room_name);
        if (!crusades)
            add_line(locator, kQuickAccess);
        break;
    case LocateStatus::examining_battles:
    case LocateStatus::in_battle:
        if (crusades) {
            add_line(locator, "This person is in the Darien Crusades and is engaged in battle.");
        } else {
            add_line(locator, "This person is engaged in battle.");
            add_line(locator, kQuickAccess);
        }
        break;
    case LocateStatus::other_server:
        add_line(locator, "This person is logged in on another server:");
        add_line(locator, report->server_name);
        break;
    case LocateStatus::no_such_user:
        add_line(locator, "This person does not exist.");
        break;
    case LocateStatus::viewing_pages:
        add_line(locator, "This person is reading news or help.");
        if (!crusades)
            add_line(locator, kQuickAccess);
        break;
    default:
        add_line(locator, "This person could not be found.");
        break;
    }
}

void add_battle_rows(screens::Locator* locator, const GameLocateReport* report) {
    if (report->game_id[0] == '\0') {
        add_line(locator, "Unable to find game: ", locator->query, ".");
        return;
    }
    add_line(locator, report->name);
    add_line(
        locator,
        report->type == kCrusadesBattle ? "This is a Darien Crusades battle." : kQuickAccess
    );
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_gatherings
