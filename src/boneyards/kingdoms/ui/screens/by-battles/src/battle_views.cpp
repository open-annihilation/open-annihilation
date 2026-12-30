// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' rules for the shared battle list and host panel, and the words
// and pictures its battle screens show for a battle.

#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/shown_text.hpp"

#include <algorithm>
#include <iterator>

namespace oa::boneyards::kingdoms_ui_screens_by_battles {
namespace {

using screens::GameMode;
using screens::GameModeEntry;
using screens::GameSetupType;
using screens::PlayersRule;

// Kingdoms' own types; the first three are the shared ones.
constexpr auto kClashOfNations = static_cast<GameMode>(4);
constexpr auto kCrusadesUnits = static_cast<GameMode>(6);
constexpr auto kRevisedBalance = static_cast<GameMode>(7);

constexpr GameModeEntry kBattleTypes[] = {
    {"For Fun", GameMode::for_fun},
    {"Duel", GameMode::duel},
    {"Winner Takes All", GameMode::winner_takes_all},
    {"Clash of Nations", kClashOfNations},
    {"Crusades Units Testing", kCrusadesUnits},
    {"Revised Balance", kRevisedBalance},
};

constexpr GameSetupType kHostTypes[] = {
    {{"For Fun", GameMode::for_fun}, PlayersRule::any},
    {{"Duel", GameMode::duel}, PlayersRule::two_only},
    {{"Winner Takes All", GameMode::winner_takes_all}, PlayersRule::three_or_more},
    {{"Clash of Nations", kClashOfNations}, PlayersRule::two_only},
};

// The one type a battle of the Darien Crusades is hosted with.
constexpr auto kCrusadesBattle = static_cast<GameMode>(5);

constexpr GameSetupType kMetaHostTypes[] = {
    {{"Darien Crusades", kCrusadesBattle}, PlayersRule::two_or_four},
};

constexpr const char* kUnknown = "Unknown";
constexpr const char* kPasswordRequired = "Required";

constexpr int32_t kForming = 1;

// Frames of the battle icons.
constexpr int32_t kIconForming = 0;
constexpr int32_t kIconFormingForTwo = 1;
constexpr int32_t kIconFormingForFour = 2;
constexpr int32_t kIconInProgress = 3;

// Caption colours, 0x00rrggbb: the host's side in the Crusades, and a battle
// for an expansion the player does not have.
constexpr uint32_t kFirstSideColor = 0xa6775e;
constexpr uint32_t kSecondSideColor = 0x9cad82;
constexpr uint32_t kNotPlayableColor = 0x999999;

constexpr int32_t kLaunchCrusadesSideFull = 1001;
constexpr int32_t kLaunchWrongPlayerType = 7;

} // namespace

const screens::BattleListRules& battle_list_rules() {
    static constexpr screens::BattleListRules rules{
        kBattleTypes,
        std::size(kBattleTypes),
        true,
        kProgressRows,
        screens::kMostBattleNameCharacters
    };
    return rules;
}

const screens::GameSetupRules& host_rules() {
    static constexpr screens::GameSetupRules rules{kHostTypes, std::size(kHostTypes), {1, 2, 2}};
    return rules;
}

const screens::GameSetupRules& meta_host_rules() {
    static constexpr screens::GameSetupRules rules{
        kMetaHostTypes, std::size(kMetaHostTypes), {}, true
    };
    return rules;
}

const char* battle_rules_name(int32_t type) {
    for (const GameModeEntry& entry : kBattleTypes)
        if (static_cast<int32_t>(entry.mode) == type)
            return entry.name;
    return kUnknown;
}

const char* battle_death_name(int32_t on_death) {
    switch (on_death) {
    case 1:
        return "Game Ends";
    case 2:
        return "Game Continues";
    case 3:
        return "DeathMatch";
    default:
        return kUnknown;
    }
}

std::string game_time_text(int32_t minutes) {
    return minutes < 1 ? worded("Game Time: Not Available")
                       : worded("{count} Minutes", {{"{count}", std::to_string(minutes)}});
}

const char* launch_refusal_text(int32_t result, bool crusades) {
    if (result == 0)
        return nullptr;
    if (result == kLaunchCrusadesSideFull)
        return launch_message::crusades_side_full;
    if (result == kLaunchWrongPlayerType)
        return crusades ? launch_message::crusades_same_side
                        : launch_message::kingdoms_wrong_player_type;
    if (result > 0 && result < kLaunchWrongPlayerType)
        return launch_message::refused[result - 1];
    return launch_message::unknown;
}

BattleRowView battle_row_view(const BattleEntry& battle, const BattlesOptions& options) {
    BattleRowView row{};
    row.caption = battle.name;
    row.icon = battle.forming == kForming ? kIconForming : kIconInProgress;
    if (battle.forming == kForming && options.crusades) {
        if (battle.player_count == 2)
            row.icon = kIconFormingForTwo;
        else if (battle.player_count == 4)
            row.icon = kIconFormingForFour;
        if (battle.side == 1)
            row.caption_color = kFirstSideColor;
        else if (battle.side == 2)
            row.caption_color = kSecondSideColor;
    }
    if (battle.fifth_race && row.icon == kIconForming && !options.iron_plague)
        row.caption_color = kNotPlayableColor;
    return row;
}

oa::kingdoms::ui::screens_multiplayer::DialogueRow
battle_row(const BattleEntry& battle, const BattlesOptions& options) {
    const BattleRowView view = battle_row_view(battle, options);
    oa::kingdoms::ui::screens_multiplayer::DialogueRow row;
    row.text = view.caption;
    row.before = {"BYMetaGameForming.Gaf", "BYMetaGameForming", view.icon};
    row.words_from = kBattleNameColumn;
    row.picture_from = kBattlePictureRow;
    if (view.caption_color != kListCaptionColor)
        row.colour = {
            static_cast<int32_t>(view.caption_color >> 16 & 0xff),
            static_cast<int32_t>(view.caption_color >> 8 & 0xff),
            static_cast<int32_t>(view.caption_color & 0xff)
        };
    return row;
}

FormingView forming_view(const BattleEntry& battle) {
    FormingView view{};
    view.name = battle.name;
    view.type = worded(battle_rules_name(battle.type));
    view.on_death = worded(battle_death_name(battle.on_death));
    if (battle.report_count != 0)
        view.players = std::to_string(battle.report_count);
    view.host = battle.host_name;
    if (battle.has_password != 0)
        view.password = worded(kPasswordRequired);
    for (const screens::BattlePlayer& player : battle.scores) {
        if (player.user_id == 0)
            break;
        view.in_game.push_back({player.name, player.icon});
    }
    return view;
}

ProgressView progress_view(const BattleEntry& battle) {
    ProgressView view{};
    view.time = game_time_text(battle.game_time);
    view.name = battle.name;
    const auto reported = static_cast<std::size_t>(std::max(battle.report_count, 0));
    for (std::size_t i = 0; i < std::min(reported, view.rows.size()); ++i) {
        const screens::BattlePlayer& player = battle.scores[i];
        if (player.name[0] != '\0')
            view.rows[i] = {player.name, player.kills, player.losses, -1};
    }
    return view;
}

void progress_show_rank(ProgressView& view, const screens::ProfileFields& profile) {
    int32_t frame = 0;
    char name[screens::kBattleUserNameCapacity]{};
    if (!profile.get_int(profile.user, "ICON", &frame) ||
        !profile.get_string(profile.user, "LOGINNAME", name, sizeof name))
        return;
    for (ProgressRowView& row : view.rows)
        if (row.name == name) {
            row.rank_frame = frame;
            return;
        }
}

PictureSet rank_pictures(bool crusades) {
    if (crusades)
        return {"bymetaplayer\\BYMetaPlayer.tsf", "BYPlayerMetaRankIcons"};
    return {"png ranks\\BYPlayerRankIcons.tsf", "BYPlayerRankIcons"};
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_battles
