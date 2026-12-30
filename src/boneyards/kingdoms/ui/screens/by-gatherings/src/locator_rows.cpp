// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lines the locator window shows for an answer, and the menus of the names
// among them. A player in the Darien Crusades is told apart by the area, and a
// battle by its type.
#include "locator_rows.hpp"

#include "oa/boneyards/shown_text.hpp"

#include <string>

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
/// @param text the line
void add_line(screens::Locator* locator, const std::string& text) {
    if (auto* row = screens::locator_add_row(locator); row != nullptr)
        utf8::copy(row->detail, sizeof row->detail, text.c_str(), 0);
}

/// Tells whether a found person is in the Darien Crusades.
bool in_crusades(const LocateReport& report) {
    return (report.area_id & kCrusadesArea) != 0;
}

} // namespace

void add_player_rows(screens::Locator* locator, const LocateReport* report) {
    const auto status = static_cast<LocateStatus>(report->status);
    if (status == LocateStatus::logged_out) {
        add_line(
            locator, worded("Unable to find user: {player}.", {{"{player}", report->user_name}})
        );
        return;
    }
    const bool crusades = in_crusades(*report);
    add_line(locator, report->user_name);
    switch (status) {
    case LocateStatus::chatting:
        add_line(
            locator,
            worded(crusades ? "This person is in the Darien Crusades." : "This person is chatting.")
        );
        add_line(locator, worded("Area: {area}", {{"{area}", report->area_name}}));
        add_line(locator, worded("Gathering: {gathering}", {{"{gathering}", report->room_name}}));
        if (!crusades)
            add_line(locator, worded(kQuickAccess));
        break;
    case LocateStatus::examining_battles:
    case LocateStatus::in_battle:
        if (crusades) {
            add_line(
                locator, worded("This person is in the Darien Crusades and is engaged in battle.")
            );
        } else {
            add_line(locator, worded("This person is engaged in battle."));
            add_line(locator, worded(kQuickAccess));
        }
        break;
    case LocateStatus::other_server:
        add_line(locator, worded("This person is logged in on another server:"));
        add_line(locator, report->server_name);
        break;
    case LocateStatus::no_such_user:
        add_line(locator, worded("This person does not exist."));
        break;
    case LocateStatus::viewing_pages:
        add_line(locator, worded("This person is reading news or help."));
        if (!crusades)
            add_line(locator, worded(kQuickAccess));
        break;
    default:
        add_line(locator, worded("This person could not be found."));
        break;
    }
}

void add_battle_rows(screens::Locator* locator, const GameLocateReport* report) {
    if (report->game_id[0] == '\0') {
        add_line(locator, worded("Unable to find game: {game}.", {{"{game}", locator->query}}));
        return;
    }
    add_line(locator, report->name);
    add_line(
        locator,
        worded(report->type == kCrusadesBattle ? "This is a Darien Crusades battle." : kQuickAccess)
    );
}

void add_found_battle_row(screens::Locator* locator, const GameLocateReport* report) {
    if (report->game_id[0] == '\0')
        add_battle_rows(locator, report);
    else
        add_line(locator, report->name);
}

std::vector<QuickLine> person_lines(const LocateReport& report) {
    const auto status = static_cast<LocateStatus>(report.status);
    if (status == LocateStatus::logged_out || status == LocateStatus::no_such_user)
        return {};
    // The Crusades come before what the person does there, on this server or another.
    if (in_crusades(report))
        return {QuickLine::crusades};
    switch (status) {
    case LocateStatus::chatting:
        return {QuickLine::view_profile, QuickLine::go_to, QuickLine::page_person};
    case LocateStatus::examining_battles:
    case LocateStatus::in_battle:
        return {QuickLine::find_battle, QuickLine::page_person};
    case LocateStatus::other_server:
        return {QuickLine::go_to_server};
    case LocateStatus::viewing_pages:
        return {QuickLine::view_profile, QuickLine::page};
    default:
        return {};
    }
}

std::vector<QuickLine> battle_lines(const GameLocateReport& report) {
    if (report.game_id[0] == '\0')
        return {};
    if (report.type == kCrusadesBattle)
        return {QuickLine::crusades};
    if (report.forming)
        return {QuickLine::view_battle, QuickLine::join_battle};
    return {QuickLine::view_battle};
}

const char* quick_line_text(QuickLine line) {
    switch (line) {
    case QuickLine::view_profile:
        return "View Profile";
    case QuickLine::go_to:
        return "Go to";
    case QuickLine::page_person:
        return "Page Person";
    case QuickLine::find_battle:
        return "Find Battle";
    case QuickLine::go_to_server:
        return "Go to Server";
    case QuickLine::page:
        return "Page";
    case QuickLine::crusades:
        return "Darien Crusades";
    case QuickLine::view_battle:
        return "View Battle";
    case QuickLine::join_battle:
        return "Join Battle";
    }
    return "";
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_gatherings
