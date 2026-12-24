// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menus opened during a battle: the pause banner, the leader board, the
// battle menu, game information, diplomacy, multiplayer control, exit, the
// reject dialogue, and the save and load list.
#pragma once

#include <span>
#include <string_view>

#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/frontend/options.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/data/persist/save-01.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"

#include <memory>
#include <sstream>

namespace oa::kingdoms::ui::ingame_menus {

namespace screens = frontend::screens;
namespace bank = oa::data::save_bank;
using Click = frontend::messages::ControlClick;
using BattleMenu = screens::LeaveDialog;

struct Menus;
struct ActionHooks;

#pragma pack(push, 1)

/// Player rows follow the root of the leader board.
struct LeaderBoard {
    oa_ref32 root{};
    /// The listed players, highest score first, then zero.
    oa_ref32 rows[10]{};
    /// The player listed first at the previous fill, zero before the first.
    oa_ref32 leader{};
};

OA_ASSERT_SIZE(LeaderBoard, 0x30);
OA_ASSERT_OFFSET(LeaderBoard, root, 0);
OA_ASSERT_OFFSET(LeaderBoard, rows, 4);
OA_ASSERT_OFFSET(LeaderBoard, leader, 0x2c);

/// The match services the leader board reads. Each one reached must be bound.
struct LeaderBoardHooks {
    void* context{};
    /// Returns the reference a row stores for this seat's player.
    oa_ref32 (*player_reference)(void*, uint8_t seat){};
    /// Returns the player a nonzero row reference names.
    const KingdomsPlayer& (*player)(void*, oa_ref32 row){};
    /// Returns the setup block a player's information reference names.
    const KingdomsPlayerInfo& (*info)(void*, oa_ref32 player_info){};
    /// Reads the game mode of a mission: 1 single player, 2 skirmish, 3 network.
    int32_t (*mission_kind)(void*, oa_ref32 mission){};
    /// Returns the translated text for a word of the language table.
    const char* (*lookup)(void*, const char* key){};
    /// Loads one frame of a picture file as the window's picture.
    void (*load_frame)(
        void*, KingdomsWindow&, const char* file, const char* sequence, int32_t frame, int32_t flags
    ){};
    /// Posts a line to the message list as the game's own announcement.
    void (*announce)(void*, const char* line){};
};

/// Diplomacy keeps the last group name it looked up.
struct Diplomacy {
    frontend::screens::HelpDialog dialog{};
    char group[10]{};
    uint8_t team_victory{};
    /// How many players the dialog could list when it was filled.
    int32_t listed{};
    oa_ref32 held{};

    /// Restores the battle display and closes this dialog.
    /// @param[in,out] hooks display and dialog owners
    void destroy(ActionHooks& hooks);
};

OA_ASSERT_SIZE(Diplomacy, 0xb4);
OA_ASSERT_OFFSET(Diplomacy, dialog, 0);
OA_ASSERT_OFFSET(Diplomacy, group, 0xa1);
OA_ASSERT_OFFSET(Diplomacy, team_victory, 0xab);
OA_ASSERT_OFFSET(Diplomacy, listed, 0xac);
OA_ASSERT_OFFSET(Diplomacy, held, 0xb0);

/// The watcher row follows the ordinary dialog.
struct ControlDialog {
    screens::HelpDialog dialog{};
    uint8_t watcher[5]{};
};

OA_ASSERT_SIZE(ControlDialog, 0xa6);
OA_ASSERT_OFFSET(ControlDialog, dialog, 0);
OA_ASSERT_OFFSET(ControlDialog, watcher, 0xa1);

/// Controls and directory retained between clicks. The live row stream belongs to Menus.
struct SaveLoadGame {
    screens::HelpDialog dialog{};
    oa_ref32 list{};
    oa_ref32 edit{};
    oa_ref32 side{};
    oa_ref32 map{};
    oa_ref32 time{};
    oa_ref32 radar{};
    oa_ref32 names{};
    uint8_t row_storage[0x80]{};
    uint32_t row_position{};
    uint8_t row_tail[12]{};
    uint8_t loading{};
    oa_ref32 held{};
    char folder[256]{};

    /// Releases the names, desktop hold and row template before the dialog.
    ///
    /// @param[in,out] menus screen owners and open counts
    void destroy(Menus& menus);
};

#pragma pack(pop)
OA_ASSERT_SIZE(SaveLoadGame, 0x252);
OA_ASSERT_OFFSET(SaveLoadGame, dialog, 0);
OA_ASSERT_OFFSET(SaveLoadGame, list, 0xa1);
OA_ASSERT_OFFSET(SaveLoadGame, edit, 0xa5);
OA_ASSERT_OFFSET(SaveLoadGame, side, 0xa9);
OA_ASSERT_OFFSET(SaveLoadGame, map, 0xad);
OA_ASSERT_OFFSET(SaveLoadGame, time, 0xb1);
OA_ASSERT_OFFSET(SaveLoadGame, radar, 0xb5);
OA_ASSERT_OFFSET(SaveLoadGame, names, 0xb9);
OA_ASSERT_OFFSET(SaveLoadGame, row_storage, 0xbd);
OA_ASSERT_OFFSET(SaveLoadGame, row_position, 0x13d);
OA_ASSERT_OFFSET(SaveLoadGame, row_tail, 0x141);
OA_ASSERT_OFFSET(SaveLoadGame, loading, 0x14d);
OA_ASSERT_OFFSET(SaveLoadGame, held, 0x14e);
OA_ASSERT_OFFSET(SaveLoadGame, folder, 0x152);

/// Checks a save name's final component for permitted characters and spaces.
/// @param path terminated path
/// @return true when the component is accepted
/// @quirk Only the first 515 bytes of the component are checked.
[[nodiscard]] bool ui_accept_filename_chars(const char* path);

/// Services for battle screens. Every call reached must be bound or the program stops.
struct MenuHooks {
    void* context{};
    /// Clears the active command and cancels any pending placement in the HUD.
    void (*cancel_command)(void*, KingdomsGame&){};
    /// Restores the desktop after Resume.
    void (*resume)(void*){};
    /// Opens the save chooser for zero or the load chooser for one.
    void (*choose_save)(void*, int32_t){};
    /// Returns the briefing reference after preparing the mission text.
    oa_ref32 (*briefing)(void*, oa_ref32 mission){};
    /// Returns the mission's map caption.
    const char* (*map_name)(void*, oa_ref32 mission){};
    /// Fills the players' alliance controls in this dialog.
    void (*alliances)(void*, Diplomacy&){};
    /// Fills the watcher row in this dialog.
    void (*watchers)(void*, ControlDialog&){};
    /// Saves a group and its controls into the supplied row stream.
    void (*write_row)(void*, std::ostream&, KingdomsWindow&){};
    /// Builds one group from the stream and returns its window.
    KingdomsWindow& (*read_row)(void*, std::istream&){};
    /// Rebuilds the names buffer and list, updating the selection.
    void (*fill_names)(void*, SaveLoadGame&, std::istream&){};
    /// Returns the filename at the selected zero-based index in the names block.
    const char* (*filename)(void*, oa_ref32 names, int32_t index){};
    /// Removes the selected file.
    void (*erase)(void*, const char* path){};
    /// Creates the save directory if necessary.
    void (*make_folder)(void*, const char* folder){};
    /// Checks the proposed filename. Only the low byte decides acceptance.
    uint8_t (*valid_name)(void*, const char* text){[](void*, const char* text) -> uint8_t {
        return ui_accept_filename_chars(text);
    }};
    /// Builds a path with the current profile and extension in the supplied buffer.
    void (*save_path)(
        void*, char (&path)[256], const char* folder, const char* name, const char* extension
    ){};
    /// Writes the scenario and summary with the supplied description and flag.
    void (*write_summary)(void*, const char* path, const char* description, int32_t flag){};
    /// Replaces the edit's string and updates the caret.
    void (*set_name)(void*, KingdomsSingleEdit&, const char* text){};
    /// Opens the child on a desktop that retains its own dialog stack.
    void (*open_exit)(void*, const char* file){};
    /// Asks the host to open the game's Options dialog over the menu. Null opens
    /// it here, on the match's own options.
    void (*open_options)(void*){};
    /// Asks the host to open Game Information over the menu. Null opens it here.
    void (*open_information)(void*){};
    /// Asks the host to open Diplomacy in place of the menu. Null opens it here.
    void (*open_diplomacy)(void*){};
    /// Asks the host to open Control over the menu. Null opens it here.
    void (*open_control)(void*){};
};

/// Live battle, screen services, and the flags shared with the closing handlers.
/// Each row template belongs to the single open screen of its kind.
struct Menus {
    KingdomsGame& game;
    KingdomsMatchSettings& settings;
    screens::ScreenMenuState& counts;
    const screens::ScreenHooks& screen;
    const frontend::DialogHooks& dialogs;
    const gui::DesktopRecords& desktop;
    const MenuHooks& hooks;
    gui::ListSelectHooks selection{};
    gui::SliderListHooks brushes{};
    present::core::ImageSlotHooks images{};
    KingdomsUi* ui{};
    frontend::OptionsRoot* options{};
    const frontend::OptionsHooks* option_hooks{};
    uint8_t options_saved{};
    uint8_t f2_open{};
    uint8_t info_open{};
    uint8_t control_open{};
    uint32_t restrict_control{};
    oa_ref32 banner_calls{};
    oa_ref32 f2_calls{};
    oa_ref32 settings_calls{};
    oa_ref32 diplomacy_calls{};
    oa_ref32 exit_calls{};
    oa_ref32 save_calls{};
    const char* campaign{};
    const char* profile{};
    bank::FileSource files{};
    char loaded_path[frontend::k_saved_path_bytes]{};
    frontend::SavedGameOutput load_output{};
    std::stringstream setting_rows{};
    std::stringstream save_rows{};
};

/// Opens the paused label from its screen stream.
///
/// @param[out] banner label storage
/// @param menus screen services
/// @return the loaded label
KingdomsStatic& ui_open_paused_banner(KingdomsStatic& banner, const Menus& menus);

/// Loads the leader board with no rows counted and a zero root if no widget was read.
///
/// @param[out] board leader board storage
/// @param menus screen services
/// @return the loaded board
LeaderBoard& ui_open_leaderboard(LeaderBoard& board, const Menus& menus);

/// Lists the players still in the match by score and announces a new leader.
///
/// A seat is listed when it is occupied, playing (status 1, 2 or 3) with an
/// index other than 10 and either a unit limit or no built count, or when it
/// has a built count and no unit limit even if unoccupied. An occupied seat
/// whose setup is marked open is never listed. Rows are ordered by score,
/// highest first; ties keep their seat order only as far as the exchange
/// order allows. When the first row differs from the previous leader and
/// there was one, the new leader's name and HAS_TAKEN_THE_LEAD are posted.
///
/// @param[in,out] board rows and the previous leader
/// @param game seats in seat order
/// @param hooks player references, translations and the message list
void ui_announce_score_leader(
    LeaderBoard& board, const KingdomsGame& game, const LeaderBoardHooks& hooks
);

/// Shows the leader board while the scorecard is on outside single player,
/// otherwise hides it.
///
/// The board sits 128 pixels in from the right edge of the display, below the
/// game clock when the clock is shown. The headers take their translated
/// captions, the rows are listed with ui_announce_score_leader, and each row
/// group shows the player's side logo in the player's colour, the name, kills,
/// losses and score. A player who has left, is out, or is not in play has the
/// name in brackets. Groups past the listed players are hidden.
///
/// @param[in,out] board loaded board and its rows
/// @param game scorecard switch, mission, sides and seats
/// @param display_width width of the display in pixels
/// @param clock_shown whether the game clock is displayed at the top
/// @param records the desktop's windows
/// @param hooks player references, translations, pictures and the message list
void ui_fill_leaderboard(
    LeaderBoard& board,
    const KingdomsGame& game,
    int32_t display_width,
    bool clock_shown,
    const gui::DesktopRecords& records,
    const LeaderBoardHooks& hooks
);

/// Opens the appropriate battle menu and suspends the active command.
///
/// @param[in,out] menus live battle and desktop
/// @return the menu reference, zero on allocation failure, or the open byte on a repeated request
oa_ref32 ui_open_f2_menu(Menus& menus);

/// Releases the battle menu's desktop hold and clears its open byte.
///
/// @param[in,out] menu closing dialog
/// @param[in,out] menus live battle and desktop
void ui_destroy_f2_menu(BattleMenu& menu, Menus& menus);

/// Routes the clicked battle button to its screen or resumes play.
///
/// @param[in,out] menu active battle menu
/// @param click button notification
/// @param[in,out] menus live battle and desktop
/// @return the new exit dialog when opened, otherwise null
BattleMenu* ui_bind_pause_menu(BattleMenu& menu, const Click& click, Menus& menus);

/// Looks up the live F2 dialog under the desktop lock.
///
/// @param menus desktop and dialog methods
/// @return the battle menu or null if absent or of another class
BattleMenu* ui_open_f2_dialog(const Menus& menus);

/// Tests the active menu and its ancestors.
///
/// @param menus desktop and dialog methods
/// @return the menu's enabled byte for a root or the chain's visibility for a child
uint8_t ui_f2_menu_enabled(const Menus& menus);

/// Hides a visible menu and drops its open counts.
///
/// @param[in,out] menus desktop and dialog counters
void ui_hide_f2_menu(Menus& menus);

/// Restores the battle menu and its open counts.
///
/// @param[in,out] menus desktop and dialog counters
void ui_show_f2_menu(Menus& menus);

/// Marks the battle menu for destruction.
///
/// @param menus desktop containing the menu
void ui_close_f2_menu(const Menus& menus);

/// Opens the briefing or settings page and holds the desktop or pauses the battle.
///
/// @param[in,out] menus battle state and dialog owners
/// @return the dialog reference, zero on allocation failure, or the existing open byte
oa_ref32 ui_open_game_information(Menus& menus);

/// Fills the settings list in display order and selects its first row.
///
/// @param[out] page settings panel and its controls
/// @param[in,out] info parent with the placement guide
/// @param[in,out] menus rules and row stream
/// @return the filled panel
frontend::InformationPage& ui_bind_game_settings(
    frontend::InformationPage& page, frontend::GameInformation& info, Menus& menus
);

/// Reads one copy of the setting template and labels both columns.
///
/// @param[in,out] menus settings row stream and screen services
/// @param attribute left column
/// @param setting right column
/// @return the new row
KingdomsWindow& ui_read_setting_row(Menus& menus, const char* attribute, const char* setting);

/// Opens diplomacy and builds the alliance controls.
///
/// @param[out] dialog diplomacy storage
/// @param[in,out] menus desktop and screen services
/// @return the loaded dialog
Diplomacy& ui_open_diplomacy(Diplomacy& dialog, Menus& menus);

/// Opens the multiplayer controls and fills the watcher row.
///
/// @param[out] dialog control storage
/// @param[in,out] menus desktop and screen services
/// @return the loaded dialog
ControlDialog& ui_open_multiplayer_control(ControlDialog& dialog, Menus& menus);

/// Opens the exit choices for this mission.
///
/// @param[out] dialog exit menu storage
/// @param[in,out] menus live mission and desktop
/// @return the loaded dialog
BattleMenu& ui_open_exit_menu(BattleMenu& dialog, Menus& menus);

/// Opens a rejection notice for one player and holds the cursor during match start.
///
/// @param[out] dialog notice storage
/// @param player selected player's id
/// @param[in,out] menus battle phase and cursor services
/// @return the loaded notice
frontend::RejectPlayer&
ui_open_reject_dialogue(frontend::RejectPlayer& dialog, uint32_t player, Menus& menus);

/// Builds the saved-game chooser and fills its first preview.
///
/// @param[out] dialog chooser storage
/// @param mode one to load, any other value to save
/// @param[in,out] menus live mission and desktop
/// @return the loaded chooser
SaveLoadGame& ui_prepare_save_load_list(SaveLoadGame& dialog, int32_t mode, Menus& menus);

/// Updates the file list, summary labels and radar in that order.
///
/// @param[in,out] dialog chooser with the current folder
/// @param[in,out] menus file and display services
void ui_refresh_save_load_list(SaveLoadGame& dialog, Menus& menus);

using SavedBank = std::unique_ptr<bank::Bank, void (*)(bank::Bank*)>;

/// Opens only the summary account of a Kingdoms save.
///
/// @param path saved-game path
/// @param files file source
/// @return the open bank or null when reading failed
[[nodiscard]] SavedBank ui_read_saved_game_header(const char* path, const bank::FileSource& files);

/// Shows the selected file's side, map and elapsed time.
///
/// @param dialog chooser and label references
/// @param menus file and caption services
void ui_format_saved_game_row(const SaveLoadGame& dialog, const Menus& menus);

/// Shows a battle's radar image or hides it between missions.
///
/// @param dialog chooser and preview references
/// @param menus file and picture services
void ui_format_between_missions(const SaveLoadGame& dialog, const Menus& menus);

/// Handles a save, load, deletion, cancellation or list selection.
///
/// @param[in,out] dialog chooser and edit control
/// @param click control and notification kind
/// @param[in,out] menus file and battle services
void ui_commit_save_name(SaveLoadGame& dialog, const Click& click, Menus& menus);

/// Lists battle screens still awaiting an implementation.
///
/// @return the remaining routine names
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::ingame_menus
