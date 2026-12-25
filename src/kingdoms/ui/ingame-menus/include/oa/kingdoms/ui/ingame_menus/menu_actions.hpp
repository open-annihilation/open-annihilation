// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle desktop, its dialogs and the save name check.
#pragma once

#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/ui/console/dialog.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/anim_buttons.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"

#include <clocale>
#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::ui::ingame_menus {

#pragma pack(push, 1)

struct ChooseExitMenu {
    frontend::screens::HelpDialog dialog{};
    oa_ref32 held{};

    /// Restores the battle display and closes this dialog.
    /// @param[in,out] hooks display and dialog owners
    void destroy(ActionHooks& hooks);
};

OA_ASSERT_SIZE(ChooseExitMenu, 0xa5);
OA_ASSERT_OFFSET(ChooseExitMenu, dialog, 0);
OA_ASSERT_OFFSET(ChooseExitMenu, held, 0xa1);

/// In-game desktop. The HUD owns the build controls, banner and leader board.
struct BattleDesktop {
    frontend::screens::HelpPrefix panel{};
    uint8_t controls[0x8f]{};
    KingdomsStringObject first_line{};
    KingdomsStringObject second_line{};
    KingdomsStringObject third_line{};
    uint8_t after_lines[2]{};
    uint8_t banner[5]{};
    LeaderBoard leaderboard{};
};

OA_ASSERT_SIZE(BattleDesktop, 0x18f);
OA_ASSERT_OFFSET(BattleDesktop, panel, 0);
OA_ASSERT_OFFSET(BattleDesktop, controls, 0x99);
OA_ASSERT_OFFSET(BattleDesktop, first_line, 0x128);
OA_ASSERT_OFFSET(BattleDesktop, second_line, 0x138);
OA_ASSERT_OFFSET(BattleDesktop, third_line, 0x148);
OA_ASSERT_OFFSET(BattleDesktop, after_lines, 0x158);
OA_ASSERT_OFFSET(BattleDesktop, banner, 0x15a);
OA_ASSERT_OFFSET(BattleDesktop, leaderboard, 0x15f);

/// Number formatting and the two names used for boolean values.
struct MenuLocale {
    uint8_t before_grouping[8]{};
    oa_ref32 grouping{};
    char decimal{};
    char thousands{};
    uint8_t after_marks[2]{};
    oa_ref32 false_text{};
    oa_ref32 true_text{};
};

OA_ASSERT_SIZE(MenuLocale, 24);
OA_ASSERT_OFFSET(MenuLocale, before_grouping, 0);
OA_ASSERT_OFFSET(MenuLocale, grouping, 8);
OA_ASSERT_OFFSET(MenuLocale, decimal, 12);
OA_ASSERT_OFFSET(MenuLocale, thousands, 13);
OA_ASSERT_OFFSET(MenuLocale, after_marks, 14);
OA_ASSERT_OFFSET(MenuLocale, false_text, 16);
OA_ASSERT_OFFSET(MenuLocale, true_text, 20);
#pragma pack(pop)

/// Holds one digit per displayed seat, a terminator and padding up to the selection.
struct BootQueue {
    char seats[12]{};
    int32_t selected{};
};

/// The desktop's match and window owners. Required calls end the program
/// with their name when unset. Zero allocations leave optional controls absent.
struct ActionHooks {
    void* context{};
    gui::WidgetHooks& widgets;
    frontend::screens::ScreenHooks& screens;
    frontend::screens::ScreenMenuState& state;
    frontend::DialogHooks& dialogs;
    oa_ref32 diplomacy_calls{};
    oa_ref32 exit_calls{};
    oa_ref32 desktop_calls{};
    KingdomsFontHandler* fonts{};
    oa_ref32 font_file{}; ///< owner's Font48.gaf name
    /// Opens F2 when the four blocking dialogs are absent. Required then.
    void (*open_menu)(void*){};
    /// Restores the saved HUD state for a live hold. Required before freeing it.
    void (*restore)(void*, oa_ref32 hold){};
    /// Gives selected units to the checked seat. Required for a transfer.
    void (*share_units)(void*, uint8_t seat){};
    /// Updates shared vision for this seat. Required for every displayed row.
    void (*share_map)(void*, uint8_t seat, bool enabled){};
    /// Handles the prompt result and advances the rejection queue. Required for a prompt.
    void (*reject_answer)(int32_t choice){};
    /// Rebuilds sight with the active match settings. Required when watching.
    void (*refill_sight)(void*){};
    /// Marks the defeat banner closed after a refill. Required when watching.
    void (*close_defeat)(void*){};
    /// Sends updated player setup after declining. Required for that answer.
    void (*send_setup)(void*){};
    /// Initialises the desktop's build controls. Required on creation.
    void (*build_buttons)(void*, BattleDesktop&){};
    /// Creates the pause banner in the desktop. Required on creation.
    void (*pause_banner)(void*, BattleDesktop&){};
    /// Opens the desktop's leader board. Required on creation.
    void (*leaderboard)(void*, BattleDesktop&){};
    /// Builds a bottom bar in the allocated block from the source panel. Required when present.
    void (*bottom_bar)(void*, oa_ref32 block, KingdomsPanel& source){};
    /// Binds the HUD's five groups. Required on creation.
    void (*bind_hud)(void*, BattleDesktop&){};
    /// Updates and returns the mission's briefing reference. Required on creation.
    oa_ref32 (*briefing)(void*, oa_ref32 mission){};
    /// Reads the full game mode of a mission. Required for briefing and menu selection.
    int32_t (*mode)(void*, oa_ref32 mission){};
    /// Opens the briefing in the allocated block. Required when created.
    void (*show_briefing)(void*, oa_ref32 block){};
    /// Loads a picture, returning its signed handle. Required for an installed picture.
    int32_t (*load_picture)(void*, const char* path, int32_t option){};
    /// Refreshes the console before the desktop is released. Required on creation.
    void (*refresh)(void*, console::ConsoleDialog&){};
};

/// Holds the desktop counters and the font retained for chat.
struct DesktopState {
    uint32_t counter{};
    uint16_t state{};
    int32_t chat_font{};
    uint8_t warm_menus{};
};

/// Checks all four blocking dialogs before opening the battle menu.
/// @param[in,out] hooks desktop lookup, locking and menu services
void ui_lookup_ingame_dialogs(ActionHooks& hooks);

/// Constructs the desktop and warms the picture and menu caches.
/// @param[out] desktop in-game panel and its HUD
/// @param file screen file in the owner's store
/// @param[in,out] state battle counters and retained chat font
/// @param game active mission and unit definitions
/// @param[in,out] console battle console to refresh
/// @param[in,out] hooks display, file and screen services
/// @return the constructed desktop
BattleDesktop& ui_build_ingame_menu(
    BattleDesktop& desktop,
    oa_ref32 file,
    DesktopState& state,
    KingdomsGame& game,
    console::ConsoleDialog& console,
    ActionHooks& hooks
);

/// Opens and immediately closes a menu to load its pictures.
/// @param file dialog file name
/// @param game active match for dialog placement
/// @param[in,out] hooks screen and widget owners
void ui_cycle_panel(const char* file, KingdomsGame& game, ActionHooks& hooks);

/// The match services the rows of Diplomacy and Control read. Each one reached must be bound.
struct AllianceHooks {
    void* context{};
    /// Returns the setup block a player's information reference names.
    const KingdomsPlayerInfo& (*info)(void*, oa_ref32 player_info){};
    /// Returns the picture handle of one frame of a picture file, or -1.
    int32_t (*frame_id)(
        void*, const char* file, const char* sequence, int32_t frame, int32_t flags
    ){};
};

/// Counts the players in play: occupied, status 1, 2 or 3, an index other than
/// 10, a unit limit or no built count, and a setup not marked open.
/// @param game seats in seat order
/// @param hooks player information
/// @return the count
[[nodiscard]] int32_t ui_count_listed_players(const KingdomsGame& game, const AllianceHooks& hooks);

/// Fills the diplomacy rows, one numbered group per other player in play.
///
/// Rows follow seat order and skip the local player, players not in play and
/// setups marked open; at most eight rows are filled, and groups 0 to 6 past the
/// filled rows are hidden. Each row shows the side logo in the player's
/// colour, the name, the Chat box (from the console's recipients), the team,
/// and the AutoShareMana and ShareMapAndLOS boxes (from the local player's
/// share and sight rows). Chat is greyed for a watching player. The sharing
/// boxes are greyed for a watching player, for an ally the local player does
/// not have, and while either setup is marked open, which also greys
/// ShareUnits.
/// @param[in,out] dialog loaded dialog; its group name and listed count change
/// @param game seats, sides and the local player
/// @param console chat recipients
/// @param records the dialog's windows
/// @param screen text lock and caption services
/// @param hooks player information and pictures
void ui_bind_alliance_toggles(
    Diplomacy& dialog,
    const KingdomsGame& game,
    const console::ConsoleDialog& console,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks
);

/// Fills the host's Control rows, one numbered group per player who can be put out.
///
/// Rows follow seat order and hold every seated player but a host, the ones
/// whose setup is marked open too; at most eight rows are filled, and groups 0
/// to 6 past the filled rows are hidden. Each row shows the side logo in the
/// player's colour and the name. The dialog keeps the local player's watching
/// flag and the count of the listed players, and the queue starts empty.
/// @param[in,out] dialog loaded dialog; its watching flag, count and rows change
/// @param game seats, sides and the local player
/// @param[out] queue the players Ok will ask about
/// @param records the dialog's windows
/// @param screen text lock and caption services
/// @param hooks player information and pictures
void ui_bind_watcher_row(
    ControlDialog& dialog,
    const KingdomsGame& game,
    BootQueue& queue,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks
);

/// Fills the diplomacy rows again when the number of listed players has changed, and says so.
///
/// The notice is a message box with an OK button. It gets the word
/// DIPLOMACY_RESET_AFTER_PLAYER_NUM_CHANGE, which the box looks up. An unchanged
/// count leaves everything as it is.
/// @param[in,out] dialog open dialog, with the count of its last fill
/// @param game seats, sides and the local player
/// @param console chat recipients
/// @param records the dialog's windows, and the store the notice is made in
/// @param screen text lock and caption services
/// @param hooks player information and pictures
/// @param notices message box services
void ui_reset_diplomacy_for_players(
    Diplomacy& dialog,
    const KingdomsGame& game,
    const console::ConsoleDialog& console,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks,
    const frontend::DialogHooks& notices
);

/// Fills the Control rows again when the number of listed players has changed, and says so.
///
/// The notice is a message box with an OK button. It gets the word
/// CONTROL_RESET_AFTER_PLAYER_NUM_CHANGE, which the box looks up. An unchanged
/// count leaves everything as it is.
/// @param[in,out] dialog open dialog, with the count of its last fill
/// @param game seats, sides and the local player
/// @param[in,out] queue the players Ok will ask about, emptied by a fill
/// @param records the dialog's windows, and the store the notice is made in
/// @param screen text lock and caption services
/// @param hooks player information and pictures
/// @param notices message box services
/// @quirk A lamp stays lit in its place, so after a fill it is the lamp of the player now in that row.
/// @quirk The count leaves out a player whose setup is marked open, who has a row all the same.
/// When such a player leaves, the rows stay as they were.
void ui_reset_control_for_players(
    ControlDialog& dialog,
    const KingdomsGame& game,
    BootQueue& queue,
    const gui::DesktopRecords& records,
    const frontend::screens::ScreenHooks& screen,
    const AllianceHooks& hooks,
    const frontend::DialogHooks& notices
);

/// Handles a diplomacy button and commits the displayed choices on Ok.
/// @param[in,out] menu dialog receiving the click
/// @param note notification with the sending control
/// @param[in,out] game players and their mana shares
/// @param[in,out] console chat recipients
/// @param[in,out] hooks widget and sharing services
void ui_handle_diplomacy_buttons(
    Diplomacy& menu,
    const Click& note,
    KingdomsGame& game,
    console::ConsoleDialog& console,
    ActionHooks& hooks
);

/// Whether this seat has a row in the host's player controls.
/// @param player seat to check
/// @param hooks match widget store
bool boot_candidate(const KingdomsPlayer& player, const ActionHooks& hooks);

/// Appends the digits of checked seats in player order.
/// @param[in,out] panel multiplayer controls
/// @param game seats to scan
/// @param[in,out] queue selected seats
/// @param[in,out] hooks window store and control classes
/// @quirk Missing groups end the scan even at an empty seat.
void ui_checked_boot_seats(
    KingdomsWindow& panel, const KingdomsGame& game, BootQueue& queue, ActionHooks& hooks
);

/// Asks about the next player or dismisses the completed multiplayer controls.
/// @param[in,out] queue player digits and the current selection
/// @param game names for the prompt
/// @param[in,out] hooks desktop and message box owners
void ui_open_control_or_reject(BootQueue& queue, const KingdomsGame& game, ActionHooks& hooks);

/// Changes visibility or sends the local player's updated setup after defeat.
/// @param choice result of the watch prompt
/// @param game match containing the local player
/// @param[in,out] settings sight and mapping options
/// @param[in,out] hooks player information store, sight and network services
void ui_apply_watch_game_result(
    int32_t choice, const KingdomsGame& game, KingdomsMatchSettings& settings, ActionHooks& hooks
);

/// Finds the start of the final component, ignoring a final backslash in the search.
/// @param path terminated path
/// @return byte position of the component, or -1 for an empty path
[[nodiscard]] std::ptrdiff_t ui_find_last_backslash(const char* path);

/// Copies numeric punctuation, grouping and boolean labels into the screen's locale.
/// @param[in,out] locale numeric formatting record
/// @param source active numeric conventions
/// @param store owner of the new strings
void ui_apply_locale(MenuLocale& locale, const std::lconv& source, const gui::ToolkitStore& store);

/// Supplies the affirmative boolean label.
/// @return the constant true label
[[nodiscard]] const char* ui_locale_true_text();
} // namespace oa::kingdoms::ui::ingame_menus
