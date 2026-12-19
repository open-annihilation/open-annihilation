// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The leader board shown over the battle while the scorecard is on.
#include "oa/kingdoms/ui/ingame_menus.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <cstdio>
#include <tuple>
#include <utility>

namespace oa::kingdoms::ui::ingame_menus {
namespace {
constexpr uint16_t scorecard_shown = 0x8;
constexpr int32_t single_player = 1;
constexpr int32_t right_inset = 0x80;
constexpr int32_t below_clock = 0x19;
constexpr int32_t caption_state = 1;
constexpr int32_t name_style = 1;
constexpr int32_t number_style = 0;
constexpr int32_t logo_state = 1;
constexpr int32_t logo_flags = 0x12;
constexpr uint8_t no_index = 10;
constexpr int row_count = 10;
/// The game formats each announcement into a line of this many bytes.
constexpr size_t line_bytes = 128;
/// A group name is at most two digits; the game keeps a buffer of this size.
constexpr size_t group_bytes = 12;
constexpr size_t sequence_bytes = 32;
/// Room for a bracketed player name.
constexpr size_t bracket_bytes = 36;
constexpr char group_class[] = "GroupBox";

template <class T>
T need(T fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

bool playing(const KingdomsPlayer& p) {
    return p.status == 1 || p.status == 2 || p.status == 3;
}

bool open_setup(const KingdomsPlayer& p, const LeaderBoardHooks& hooks) {
    const auto& info = need(hooks.info, "player information")(hooks.context, p.player_info);
    return (info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
}

const KingdomsPlayer& row_player(const LeaderBoardHooks& hooks, oa_ref32 row) {
    return need(hooks.player, "leader board player")(hooks.context, row);
}

int32_t score(const KingdomsPlayer& p) {
    return static_cast<int32_t>(p.score);
}

/// Sets the caption the window shows in its normal state.
void caption(
    const gui::DesktopRecords& records, KingdomsWindow& window, const char* text, int32_t style
) {
    gui::gui_set_state_text(records, window, caption_state, text, style);
}
} // namespace

void ui_announce_score_leader(
    LeaderBoard& board, const KingdomsGame& game, const LeaderBoardHooks& hooks
) {
    int count = 0;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& p = game.players[seat];
        const bool in_play = p.occupied && playing(p) && p.index != no_index &&
                             (p.unit_limit != 0 || p.units_built == 0);
        const bool built_only = p.unit_limit == 0 && p.units_built != 0;
        if ((in_play || built_only) && (!p.occupied || !open_setup(p, hooks)))
            board.rows[count++] =
                need(hooks.player_reference, "player reference")(hooks.context, seat);
    }
    for (int i = 1; i < count; ++i) {
        for (int j = i; j < count; ++j) {
            if (score(row_player(hooks, board.rows[i - 1])) <
                score(row_player(hooks, board.rows[j])))
                std::swap(board.rows[i - 1], board.rows[j]);
        }
    }
    for (int i = count; i < row_count; ++i)
        board.rows[i] = 0;
    const auto first = board.rows[0];
    if (first != board.leader && board.leader != 0) {
        const char* taken = need(hooks.lookup, "lookup")(hooks.context, "HAS_TAKEN_THE_LEAD");
        char line[line_bytes]{};
        std::snprintf(line, sizeof line, "%s %s", row_player(hooks, first).name, taken);
        need(hooks.announce, "announce")(hooks.context, line);
    }
    board.leader = first;
}

void ui_fill_leaderboard(
    LeaderBoard& board,
    const KingdomsGame& game,
    int32_t display_width,
    bool clock_shown,
    const gui::DesktopRecords& records,
    const LeaderBoardHooks& hooks
) {
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    auto& root = *access.resolve<KingdomsWindow>(board.root);
    if ((game.link_flags & scorecard_shown) == 0 ||
        need(hooks.mission_kind, "mission kind")(hooks.context, game.mission) == single_player) {
        root.enabled = 0;
        return;
    }
    root.enabled = 1;
    gui::gui_clamp_widget_in_parent(
        records, root, display_width - root.width - right_inset, clock_shown ? below_clock : 0
    );
    const auto lookup = need(hooks.lookup, "lookup");
    for (const auto& [name, key, style] : {
             std::tuple{"NameHeader", "LEADERBOARD_NAME", name_style},
             std::tuple{"KillsHeader", "LEADERBOARD_KILLS", number_style},
             std::tuple{"LossesHeader", "LEADERBOARD_LOSSES", number_style},
             std::tuple{"ScoreHeader", "LEADERBOARD_SCORE", number_style},
         }) {
        if (auto* header = gui::window_named(records, root, name, group_class))
            caption(records, *header, lookup(hooks.context, key), style);
    }
    ui_announce_score_leader(board, game, hooks);
    for (int i = 0; i < row_count; ++i) {
        char text[group_bytes]{};
        std::snprintf(text, sizeof text, "%d", i);
        auto* group = gui::window_named(records, root, text, group_class);
        if (!group)
            continue;
        auto* logo = gui::window_named(records, *group, "Logo", group_class);
        auto* player = gui::window_named(records, *group, "Player", group_class);
        auto* kills = gui::window_named(records, *group, "Kills", group_class);
        auto* losses = gui::window_named(records, *group, "Losses", group_class);
        auto* points = gui::window_named(records, *group, "Score", group_class);
        if (board.rows[i] == 0) {
            group->enabled = 0;
            continue;
        }
        const auto& p = row_player(hooks, board.rows[i]);
        const auto& info = need(hooks.info, "player information")(hooks.context, p.player_info);
        char sequence[sequence_bytes]{};
        std::snprintf(sequence, sizeof sequence, "%steam", game.sides[info.side].nameprefix);
        need(hooks.load_frame, "load frame")(
            hooks.context, *logo, "teamlogos.gaf", sequence, info.colour + 1, logo_flags
        );
        gui::toolkit_ops::window_set_state(logo, logo_state, access);
        const bool listed = p.occupied && playing(p) && p.index != no_index &&
                            !(p.unit_limit == 0 && p.units_built != 0) &&
                            (info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) == 0;
        char bracketed[bracket_bytes]{};
        if (!listed)
            std::snprintf(bracketed, sizeof bracketed, "(%s)", p.name);
        caption(records, *player, listed ? p.name : bracketed, name_style);
        for (const auto& [window, value] : {
                 std::pair{kills, static_cast<int32_t>(static_cast<int16_t>(p.kills))},
                 std::pair{losses, static_cast<int32_t>(static_cast<int16_t>(p.losses))},
                 std::pair{points, score(p)},
             }) {
            char number[group_bytes]{};
            std::snprintf(number, sizeof number, "%d", value);
            caption(records, *window, number, number_style);
        }
        group->enabled = 1;
    }
}

} // namespace oa::kingdoms::ui::ingame_menus
