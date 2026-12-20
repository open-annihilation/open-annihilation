// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room battles: Kingdoms' rules for the shared battle list and host
// panel, and what its battle rows, forming panel, battle in progress panel
// and rank strip show. The dialogues that draw these are built on the
// Kingdoms GUI toolkit separately; this module holds the shared battle data
// and its formatters, which the War Room session keeps and calls.
#pragma once

#include "oa/boneyards/screens/battle_list.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/service.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace oa::boneyards::kingdoms_ui_screens_by_battles {

using BattleList = oa::boneyards::screens::BattleList;
using BattleEntry = oa::boneyards::screens::BattleEntry;

/// Player rows of the battle in progress panel.
inline constexpr std::size_t kProgressRows = 8;

/// What the battle rows depend on besides the battle itself.
struct BattlesOptions {
    bool crusades{};    ///< the player is in the Darien Crusades
    bool iron_plague{}; ///< the Iron Plague expansion is installed
};

/// Kingdoms' rules for the shared battle list: every type a battle can have,
/// in one list without category rows.
///
/// @return the rules, which live as long as the program
[[nodiscard]] const oa::boneyards::screens::BattleListRules& battle_list_rules();

/// Kingdoms' rules for the shared host panel: the four types the host
/// dialogue offers and the on-death codes it sends.
///
/// @return the rules, which live as long as the program
[[nodiscard]] const oa::boneyards::screens::GameSetupRules& host_rules();

/// Names a battle's game type.
///
/// @param type game type value
/// @return the type's name, "Unknown" for any other value
[[nodiscard]] const char* battle_rules_name(int32_t type);

/// Names what a monarch's death does in a battle.
///
/// @param on_death the battle's on-death code
/// @return the wording, "Unknown" for any other code
[[nodiscard]] const char* battle_death_name(int32_t on_death);

/// Words a battle's running time.
///
/// @param minutes minutes the battle has run
/// @return "Game Time: Not Available" under one minute, otherwise "N Minutes"
[[nodiscard]] std::string game_time_text(int32_t minutes);

/// Gives the text shown when the service refuses a hosted or joined battle.
///
/// @param result the launch reply's result; 0 is no refusal
/// @param crusades true in the Darien Crusades, which words result 7 its own way
/// @return the refusal text, or null when `result` is 0
[[nodiscard]] const char* launch_refusal_text(int32_t result, bool crusades);

/// The caption colour of a battle row that takes the list's own colour.
inline constexpr uint32_t kListCaptionColor = 0xffffffff;

/// One row of the battles window.
struct BattleRowView {
    std::string caption{};                     ///< the battle's name
    int32_t icon{};                            ///< frame of the battle icons
    uint32_t caption_color{kListCaptionColor}; ///< 0x00bbggrr, or kListCaptionColor
    bool marked{};                             ///< the row a click marked

    bool operator==(const BattleRowView&) const = default;
};

/// Gives what a battle's row shows.
///
/// @param battle the battle's record
/// @param options what the battle rows depend on
/// @return the row, unmarked
[[nodiscard]] BattleRowView
battle_row_view(const BattleEntry& battle, const BattlesOptions& options);

/// What the forming panel shows.
struct FormingView {
    std::string name{};
    std::string type{};
    std::string on_death{};
    std::string players{}; ///< players reported in the battle, empty when none is
    std::string host{};
    std::string password{}; ///< "Required" for a locked battle, otherwise empty

    bool operator==(const FormingView&) const = default;
};

/// Gives what the forming panel shows for a battle.
///
/// @param battle the battle's record
/// @return the panel's words
[[nodiscard]] FormingView forming_view(const BattleEntry& battle);

/// One player's row of the battle in progress panel; an empty row is blank.
struct ProgressRowView {
    std::string name{};
    std::string kills{};
    std::string losses{};
    int32_t rank_frame{-1}; ///< frame of the rank pictures, -1 while none is shown

    bool operator==(const ProgressRowView&) const = default;
};

/// What the battle in progress panel shows.
struct ProgressView {
    std::string time{};
    std::string name{};
    std::array<ProgressRowView, kProgressRows> rows{};

    bool operator==(const ProgressView&) const = default;
};

/// Gives what the battle in progress panel shows for a battle, without rank
/// pictures.
///
/// @param battle the battle's record
/// @return the panel's words
[[nodiscard]] ProgressView progress_view(const BattleEntry& battle);

/// Puts a player's rank picture on the row that names the player. A profile
/// without a rank or a name, or of a player no row names, changes nothing.
///
/// @param[in,out] view the panel's words, from progress_view
/// @param profile the player's profile as the service answered it
void progress_show_rank(ProgressView& view, const oa::boneyards::screens::ProfileFields& profile);

/// A set of pictures in the game's files.
struct PictureSet {
    const char* file{};
    const char* name{};
};

/// Names the rank pictures the battle in progress panel uses.
///
/// @param crusades true in the Darien Crusades
/// @return the pictures
[[nodiscard]] PictureSet rank_pictures(bool crusades);

} // namespace oa::boneyards::kingdoms_ui_screens_by_battles
