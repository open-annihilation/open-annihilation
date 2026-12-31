// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rows of the two network dialogs that list the players: Diplomacy and Control.
#include "oa/kingdoms/ui/ingame_menus.hpp"

#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace oa::kingdoms::ui::ingame_menus {
namespace {
constexpr uint8_t local_status = 1;
constexpr uint8_t no_index = 10;
constexpr uint8_t watching_role = 2;
constexpr uint8_t allied = 1;
/// A check box's states: 0 greyed, 3 clear, 4 ticked; a stored byte adds 3.
constexpr int32_t greyed = 0;
constexpr int32_t box_base = 3;
constexpr int32_t logo_state = 1;
constexpr int32_t logo_frame_base = 2;
constexpr int32_t logo_flags = 0x12;
constexpr int32_t name_style = 1;
constexpr int max_rows = 8;
constexpr int hidden_rows = 7;
constexpr size_t sequence_bytes = 32;
constexpr size_t group_name_bytes = 12;
/// The digits of the queue that opening the dialog clears.
constexpr size_t queued_seats = 9;
constexpr char group_class[] = "GroupBox";
constexpr char static_class[] = "Static";
constexpr char box_class[] = "CheckBox";

template <class T>
T need(T fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

bool playing(const KingdomsPlayer& p) {
    return p.status == 1 || p.status == 2 || p.status == 3;
}

const KingdomsPlayerInfo& info_of(const KingdomsPlayer& p, const AllianceHooks& hooks) {
    return need(hooks.info, "player information")(hooks.context, p.player_info);
}

bool open_setup(const KingdomsPlayer& p, const AllianceHooks& hooks) {
    return (info_of(p, hooks).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
}

/// The seat holds a player of the battle: occupied, playing, a real index, units or none built.
bool seated(const KingdomsPlayer& p) {
    return p.occupied && playing(p) && p.index != no_index &&
           (p.unit_limit != 0 || p.units_built == 0);
}

/// The seat's player is in play: seated, with a setup not marked open.
bool in_play(const KingdomsPlayer& p, const AllianceHooks& hooks) {
    return seated(p) && !open_setup(p, hooks);
}

bool watching(const KingdomsPlayer& p, const AllianceHooks& hooks) {
    return p.occupied && info_of(p, hooks).lobby_role == watching_role;
}

/// Looks up a numbered group, keeping its decimal name in the buffer.
template <size_t Size>
KingdomsWindow*
row_group(KingdomsWindow& root, char (&name)[Size], int row, const gui::DesktopRecords& records) {
    *std::to_chars(name, name + Size - 1, row).ptr = '\0';
    return gui::window_named(records, root, name, group_class);
}

void set_state(KingdomsWindow* w, int32_t state, const gui::ToolkitAccess& access) {
    gui::toolkit_ops::window_set_state(w, state, access);
}

/// Shows a player's side logo in their colour, and their name, in one row.
void show_player(
    KingdomsWindow& group,
    const char* logo_name,
    const KingdomsPlayer& p,
    const KingdomsGame& game,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks
) {
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    const auto& info = info_of(p, hooks);
    char sequence[sequence_bytes]{};
    std::snprintf(sequence, sizeof sequence, "%steam", game.sides[info.side].nameprefix);
    auto* logo = gui::window_named(records, group, logo_name, static_class);
    const bool pictured = !sim::core::phases::unowned_seat(game.sides[info.side], info);
    if (logo)
        logo->enabled = pictured;
    if (pictured) {
        const auto picture = need(hooks.frame_id, "frame id")(
            hooks.context, "teamlogos.gaf", sequence, info.colour + logo_frame_base, logo_flags
        );
        gui::toolkit_ops::window_set_state_image(logo, logo_state, picture, access);
    }
    auto* name = need(gui::window_named(records, group, "PlayerName", static_class), "PlayerName");
    need(screen.set_caption, "set caption")(screen.context, *name, p.name, name_style);
}

/// Hides the groups past the filled rows, up to the last one the screen files hold.
template <size_t Size>
void hide_rows(
    KingdomsWindow& root, char (&name)[Size], int first, const gui::DesktopRecords& records
) {
    for (int row = first; row < hidden_rows; ++row) {
        if (auto* group = row_group(root, name, row, records))
            group->enabled = 0;
    }
}

/// Tells the player that the rows were filled again. Without room for the box nothing is shown.
void announce_fill(
    const char* word, const gui::DesktopRecords& records, const frontend::DialogHooks& notices
) {
    constexpr int32_t ok_only = 1;
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    const auto block = need(records.store.allocate, "allocate")(
        records.store.context, static_cast<uint32_t>(sizeof(frontend::KingdomsMesgBox))
    );
    if (auto* notice = access.resolve<frontend::KingdomsMesgBox>(block))
        frontend::ui_construct_message_box(*notice, word, ok_only, nullptr, notices);
}
} // namespace

int32_t ui_count_listed_players(const KingdomsGame& game, const AllianceHooks& hooks) {
    int32_t count = 0;
    for (const auto& p : game.players) {
        if (&p - game.players >= OA_KINGDOMS_PLAYER_COUNT)
            break;
        if (in_play(p, hooks))
            ++count;
    }
    return count;
}

void ui_bind_alliance_toggles(
    Diplomacy& d,
    const KingdomsGame& game,
    const console::ConsoleDialog& console,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks
) {
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    d.listed = ui_count_listed_players(game, hooks);
    const auto lock = need(screen.text_lock, "text lock")(screen.context);
    need(screen.text_acquire, "text acquire")(screen.context, lock);
    const auto& local = game.players[game.local_seat];
    int row = 0;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& p = game.players[seat];
        if (!p.occupied || p.status == local_status || !in_play(p, hooks))
            continue;
        if (row >= max_rows)
            break;
        auto* group = row_group(d.dialog.help.window, d.group, row, records);
        if (!group)
            break;
        group->enabled = 1;
        show_player(*group, "Logo", p, game, records, screen, hooks);

        auto* chat = gui::window_named(records, *group, "Chat", box_class);
        set_state(chat, console.chat_recipients[seat] + box_base, access);
        if (watching(p, hooks))
            set_state(chat, greyed, access);
        if (auto* team = gui::window_named(records, *group, "Team", static_class)) {
            auto marked = info_of(p, hooks);
            set_state(team, sim::core::phases::info_alliance_mark(marked).mark, access);
        }

        const bool blocked =
            (p.occupied && open_setup(p, hooks)) || (local.occupied && open_setup(local, hooks));
        const bool sharing_closed = watching(p, hooks) || blocked || local.allied[seat] != allied;
        auto* mana = gui::window_named(records, *group, "AutoShareMana", box_class);
        set_state(mana, local.share_with[seat] + box_base, access);
        if (sharing_closed)
            set_state(mana, greyed, access);
        auto* units = gui::window_named(records, *group, "ShareUnits", box_class);
        if (blocked)
            set_state(units, greyed, access);
        auto* sight = gui::window_named(records, *group, "ShareMapAndLOS", box_class);
        set_state(sight, local.team_follow[seat] + box_base, access);
        if (sharing_closed)
            set_state(sight, greyed, access);
        ++row;
    }
    hide_rows(d.dialog.help.window, d.group, row, records);
    need(screen.text_release, "text release")(screen.context, lock);
}

void ui_bind_watcher_row(
    ControlDialog& d,
    const KingdomsGame& game,
    BootQueue& queue,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks
) {
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    auto& root = d.dialog.help.window;
    const auto listed = static_cast<uint32_t>(ui_count_listed_players(game, hooks));
    std::memcpy(d.watcher + 1, &listed, sizeof listed);
    d.watcher[0] = static_cast<uint8_t>(
        info_of(game.players[game.local_seat], hooks).flags & OA_KINGDOMS_INFO_LOW_OPTION
    );
    if (auto* box = gui::window_named(records, root, "Watching", box_class))
        set_state(box, d.watcher[0] + box_base, access);
    const auto lock = need(screen.text_lock, "text lock")(screen.context);
    need(screen.text_acquire, "text acquire")(screen.context, lock);
    char name[group_name_bytes]{};
    int row = 0;
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT && row < max_rows; ++seat) {
        // A missing group ends the scan, at a seat with no row of its own too.
        auto* group = row_group(root, name, row, records);
        if (!group)
            break;
        const auto& p = game.players[seat];
        if (!seated(p) || info_of(p, hooks).host)
            continue;
        group->enabled = 1;
        show_player(*group, "PlayerIcon", p, game, records, screen, hooks);
        ++row;
    }
    hide_rows(root, name, row, records);
    std::fill_n(queue.seats, queued_seats, '\0');
    need(screen.text_release, "text release")(screen.context, lock);
}

void ui_reset_diplomacy_for_players(
    Diplomacy& d,
    const KingdomsGame& game,
    const console::ConsoleDialog& console,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks,
    const frontend::DialogHooks& notices
) {
    if (d.listed == ui_count_listed_players(game, hooks))
        return;
    ui_bind_alliance_toggles(d, game, console, records, screen, hooks);
    announce_fill("DIPLOMACY_RESET_AFTER_PLAYER_NUM_CHANGE", records, notices);
}

void ui_reset_control_for_players(
    ControlDialog& d,
    const KingdomsGame& game,
    BootQueue& queue,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks,
    const frontend::DialogHooks& notices
) {
    int32_t listed{};
    std::memcpy(&listed, d.watcher + 1, sizeof listed);
    if (listed == ui_count_listed_players(game, hooks))
        return;
    ui_bind_watcher_row(d, game, queue, records, screen, hooks);
    announce_fill("CONTROL_RESET_AFTER_PLAYER_NUM_CHANGE", records, notices);
}

} // namespace oa::kingdoms::ui::ingame_menus
