// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message boxes, the main menu, the game list, and the matchmaking wait.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/frontend/startup.hpp"
#include "oa/netgame/transport/wire_rules.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

/// Message box. One record for this module: the confirm box is this same
/// object. `hold` is the byte the confirm builder clears. `plain` is cleared
/// when the box is created. `keep_draw` chooses whether the text stays drawn.
/// `answer` is stored by the fill, and `owned` is the block the close releases.
#pragma pack(push, 1)

struct KingdomsMesgBox {
    KingdomsWindow window{};
    KingdomsStringObject enter{};
    KingdomsStringObject escape{};
    uint8_t count_when_open{};
    uint8_t place_when_open{};
    oa_ref32 brush{};
    uint8_t hold{};
    uint8_t dismiss_on_close{};
    uint8_t plain{};
    uint8_t keep_draw{};
    oa_ref32 answer{};
    oa_ref32 owned{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsMesgBox, 0xab);
OA_ASSERT_OFFSET(KingdomsMesgBox, window, 0);
OA_ASSERT_OFFSET(KingdomsMesgBox, enter, 0x79);
OA_ASSERT_OFFSET(KingdomsMesgBox, escape, 0x89);
OA_ASSERT_OFFSET(KingdomsMesgBox, hold, 0x9f);
OA_ASSERT_OFFSET(KingdomsMesgBox, plain, 0xa1);
OA_ASSERT_OFFSET(KingdomsMesgBox, keep_draw, 0xa2);
OA_ASSERT_OFFSET(KingdomsMesgBox, answer, 0xa3);
OA_ASSERT_OFFSET(KingdomsMesgBox, owned, 0xa7);

} // namespace oa::kingdoms::ui::frontend

namespace oa::kingdoms::ui::frontend::messages {

struct Matchmaking;

#pragma pack(push, 1)

/// Search dialog. The caller that opened it supplies the owner reference.
/// The wait counter advances only while the dialog is shown.
struct BYQuickPlay {
    KingdomsDialog window{};
    uint8_t dialog_fields[40]{};
    oa_ref32 message{};
    oa_ref32 cancel{};
    oa_ref32 ok{};
    oa_ref32 owner{};
    int32_t counter{};
    int32_t stride{};
    int32_t average_minutes{};

    /// Detaches the active search before releasing the dialog.
    ///
    /// @param[in,out] search current dialog and its screen services
    void destroy(Matchmaking& search);
};

OA_ASSERT_SIZE(BYQuickPlay, 0xbd);
OA_ASSERT_OFFSET(BYQuickPlay, window, 0);
OA_ASSERT_OFFSET(BYQuickPlay, dialog_fields, 0x79);
OA_ASSERT_OFFSET(BYQuickPlay, message, 0xa1);
OA_ASSERT_OFFSET(BYQuickPlay, cancel, 0xa5);
OA_ASSERT_OFFSET(BYQuickPlay, ok, 0xa9);
OA_ASSERT_OFFSET(BYQuickPlay, owner, 0xad);
OA_ASSERT_OFFSET(BYQuickPlay, counter, 0xb1);
OA_ASSERT_OFFSET(BYQuickPlay, stride, 0xb5);
OA_ASSERT_OFFSET(BYQuickPlay, average_minutes, 0xb9);

/// Start of a click notification, through its source control.
struct ControlClick {
    uint32_t kind{};
    oa_ref32 source{};
};

OA_ASSERT_SIZE(ControlClick, 8);
OA_ASSERT_OFFSET(ControlClick, kind, 0);
OA_ASSERT_OFFSET(ControlClick, source, 4);

#pragma pack(pop)

/// The screen loader owns the widget tree and its reference table.
/// An unset function ends the program when called.
struct MatchmakingHooks {
    void* context{};
    /// Builds the dialog in place, loading its named children and setting the three flags.
    void (*open)(void*, BYQuickPlay&, const char*, int32_t, uint8_t, uint8_t){};
    /// Releases the dialog's children, colours and text after the search is detached.
    void (*release)(void*, BYQuickPlay&){};
    /// Finds a named child of the dialog by class. Returns its reference or zero.
    oa_ref32 (*find)(void*, const BYQuickPlay&, const char*, const char*){};
    /// Resolves a nonzero reference to the live control owned by this screen.
    KingdomsWindow& (*control)(void*, oa_ref32){};
    /// Returns the shown byte of the dialog, considering all its parents.
    uint8_t (*shown)(void*, const KingdomsWindow&){};
    /// Replaces the label's text with a copy of the line in the given style.
    void (*set_caption)(void*, KingdomsWindow&, const char*, int32_t){};
};

/// The most recently opened search receives the wait caption, even when a
/// different dialog supplies the counter. The screen loader supplies the
/// reference to the search dialog's method table.
struct Matchmaking {
    MatchmakingHooks hooks{};
    BYQuickPlay* active{};
    oa_ref32 methods{};
};

inline constexpr int32_t matchmaking_ticks_per_dot = 50;
inline constexpr int32_t matchmaking_dot_phases = 3;

/// Formats the search caption and its average wait.
///
/// @param phase zero-based dot phase
/// @param average_minutes wait reported in minutes, or zero for an unknown wait
/// @return the two lines with a blank line between them
[[nodiscard]] std::string matchmaking_wait_caption(int32_t phase, int32_t average_minutes);

/// Opens the search, moves the wait label and hides the OK button.
///
/// @param[out] dialog storage for the search
/// @param[in,out] search active dialog and its screen services
/// @param owner reference to the screen that requested the search
/// @return the opened dialog
BYQuickPlay& ui_open_ok_cancel(BYQuickPlay& dialog, Matchmaking& search, oa_ref32 owner);

/// Advances the search by one visible update. Every stride refreshes the
/// caption, and after three strides the dots start over.
///
/// @param[in,out] dialog open search with a positive stride
/// @param search active search and its screen services
void ui_advance_matchmaking_wait(BYQuickPlay& dialog, const Matchmaking& search);

/// Marks the dialog for closing only on a click of its enabled Cancel button.
///
/// @param[in,out] dialog search receiving the click
/// @param search active search and its screen services
/// @param click notification with the source control's reference
void ui_handle_matchmaking_click(
    BYQuickPlay& dialog, const Matchmaking& search, const ControlClick& click
);

/// Writes the animated search caption and the average wait to the active search.
///
/// @param dialog source of the dot count and wait in minutes, with a positive stride
/// @param search active dialog and its screen services
/// @quirk A wait of one minute still reads "1 minutes."
void ui_show_matchmaking_wait(const BYQuickPlay& dialog, const Matchmaking& search);

#pragma pack(push, 1)

// Each settings group starts with its own operation table. The extra console
// and game values are carried with the other settings when a copy is made.
struct ConsoleSettings {
    oa_ref32 operations{};
    uint8_t before_no_shake[4]{};
    uint8_t no_shake{};
    uint8_t after_no_shake[5]{};
};

OA_ASSERT_SIZE(ConsoleSettings, 14);
OA_ASSERT_OFFSET(ConsoleSettings, operations, 0);
OA_ASSERT_OFFSET(ConsoleSettings, before_no_shake, 4);
OA_ASSERT_OFFSET(ConsoleSettings, no_shake, 8);
OA_ASSERT_OFFSET(ConsoleSettings, after_no_shake, 9);

struct ExtraGameSettings {
    oa_ref32 operations{};
    uint8_t corpse_allowed_frozen_bluefire_reloadtime{};
    uint8_t after_switch[3]{};
    int32_t carried_value{};
};

OA_ASSERT_SIZE(ExtraGameSettings, 12);
OA_ASSERT_OFFSET(ExtraGameSettings, operations, 0);
OA_ASSERT_OFFSET(ExtraGameSettings, corpse_allowed_frozen_bluefire_reloadtime, 4);
OA_ASSERT_OFFSET(ExtraGameSettings, after_switch, 5);
OA_ASSERT_OFFSET(ExtraGameSettings, carried_value, 8);

struct InterfaceSettings {
    oa_ref32 operations{};
    uint8_t chat_level{};
    uint8_t use_left_click{};
    uint8_t use_default_alt{};
    uint8_t display_clock{};
    int32_t text_scroll_time{};
    int32_t max_text_lines{};
    int32_t scroll_speed{};
    int32_t game_speed{};
    int32_t live_speed{};
};

OA_ASSERT_SIZE(InterfaceSettings, 28);
OA_ASSERT_OFFSET(InterfaceSettings, operations, 0);
OA_ASSERT_OFFSET(InterfaceSettings, chat_level, 4);
OA_ASSERT_OFFSET(InterfaceSettings, use_left_click, 5);
OA_ASSERT_OFFSET(InterfaceSettings, use_default_alt, 6);
OA_ASSERT_OFFSET(InterfaceSettings, display_clock, 7);
OA_ASSERT_OFFSET(InterfaceSettings, text_scroll_time, 8);
OA_ASSERT_OFFSET(InterfaceSettings, max_text_lines, 12);
OA_ASSERT_OFFSET(InterfaceSettings, scroll_speed, 16);
OA_ASSERT_OFFSET(InterfaceSettings, game_speed, 20);
OA_ASSERT_OFFSET(InterfaceSettings, live_speed, 24);

struct MusicSettings {
    oa_ref32 operations{};
    int32_t volume{};
    uint8_t enabled{};
};

OA_ASSERT_SIZE(MusicSettings, 9);
OA_ASSERT_OFFSET(MusicSettings, operations, 0);
OA_ASSERT_OFFSET(MusicSettings, volume, 4);
OA_ASSERT_OFFSET(MusicSettings, enabled, 8);

struct SoundSettings {
    oa_ref32 operations{};
    int32_t volume{};
    uint8_t sound_mode{};
    uint8_t speech_fx{};
};

OA_ASSERT_SIZE(SoundSettings, 10);
OA_ASSERT_OFFSET(SoundSettings, operations, 0);
OA_ASSERT_OFFSET(SoundSettings, volume, 4);
OA_ASSERT_OFFSET(SoundSettings, sound_mode, 8);
OA_ASSERT_OFFSET(SoundSettings, speech_fx, 9);

struct VisualSettings {
    oa_ref32 operations{};
    int32_t screen_width{};
    int32_t screen_height{};
    uint8_t hardware_cursor{};
    uint8_t damage_bars{};
    uint8_t anti_alias{};
    uint8_t draw_shadows{};
    uint8_t shading{};
    uint8_t pixel_sampling{};
    uint8_t minimize_on_deactivate{};
    uint8_t bilinear_filter{};
    uint8_t scale_all{};
    int32_t unit_scale{};
    int32_t shadow_scale{};
    int32_t unit_redraw_pct{};
};

OA_ASSERT_SIZE(VisualSettings, 33);
OA_ASSERT_OFFSET(VisualSettings, operations, 0);
OA_ASSERT_OFFSET(VisualSettings, screen_width, 4);
OA_ASSERT_OFFSET(VisualSettings, screen_height, 8);
OA_ASSERT_OFFSET(VisualSettings, hardware_cursor, 12);
OA_ASSERT_OFFSET(VisualSettings, damage_bars, 13);
OA_ASSERT_OFFSET(VisualSettings, anti_alias, 14);
OA_ASSERT_OFFSET(VisualSettings, draw_shadows, 15);
OA_ASSERT_OFFSET(VisualSettings, shading, 16);
OA_ASSERT_OFFSET(VisualSettings, pixel_sampling, 17);
OA_ASSERT_OFFSET(VisualSettings, minimize_on_deactivate, 18);
OA_ASSERT_OFFSET(VisualSettings, bilinear_filter, 19);
OA_ASSERT_OFFSET(VisualSettings, scale_all, 20);
OA_ASSERT_OFFSET(VisualSettings, unit_scale, 21);
OA_ASSERT_OFFSET(VisualSettings, shadow_scale, 25);
OA_ASSERT_OFFSET(VisualSettings, unit_redraw_pct, 29);

/// Operation tables for the seven new records, supplied by the settings owner.
struct OptionTables {
    oa_ref32 console{};
    oa_ref32 extra_game{};
    oa_ref32 match{};
    oa_ref32 interface_options{};
    oa_ref32 music{};
    oa_ref32 sound{};
    oa_ref32 visual{};
};

OA_ASSERT_SIZE(OptionTables, 28);
OA_ASSERT_OFFSET(OptionTables, console, 0);
OA_ASSERT_OFFSET(OptionTables, extra_game, 4);
OA_ASSERT_OFFSET(OptionTables, match, 8);
OA_ASSERT_OFFSET(OptionTables, interface_options, 12);
OA_ASSERT_OFFSET(OptionTables, music, 16);
OA_ASSERT_OFFSET(OptionTables, sound, 20);
OA_ASSERT_OFFSET(OptionTables, visual, 24);

#pragma pack(pop)

#pragma pack(push, 1)

/// The seven settings groups of a saved set, each a block of its own, so
/// changes to a copy do not affect the active settings.
struct SavedOptionBlocks {
    oa_ref32 console{};           ///< ConsoleSettings, 14 bytes
    oa_ref32 extra_game{};        ///< ExtraGameSettings, 12 bytes
    oa_ref32 match{};             ///< KingdomsMatchSettings, 37 bytes
    oa_ref32 interface_options{}; ///< InterfaceSettings, 28 bytes
    oa_ref32 music{};             ///< MusicSettings, 9 bytes
    oa_ref32 sound{};             ///< SoundSettings, 10 bytes
    oa_ref32 visual{};            ///< VisualSettings, 33 bytes
};

#pragma pack(pop)

OA_ASSERT_SIZE(SavedOptionBlocks, 28);
OA_ASSERT_OFFSET(SavedOptionBlocks, console, 0);
OA_ASSERT_OFFSET(SavedOptionBlocks, extra_game, 4);
OA_ASSERT_OFFSET(SavedOptionBlocks, match, 8);
OA_ASSERT_OFFSET(SavedOptionBlocks, interface_options, 12);
OA_ASSERT_OFFSET(SavedOptionBlocks, music, 16);
OA_ASSERT_OFFSET(SavedOptionBlocks, sound, 20);
OA_ASSERT_OFFSET(SavedOptionBlocks, visual, 24);

/// The game's block allocator and the table of the references it gives.
/// Only the table's owner can give a 32-bit reference, so the blocks are
/// made and resolved through it. An unset call ends the program by name.
struct OptionStore {
    void* context{};
    /// Returns a new block of the given size, or zero when none is left.
    oa_ref32 (*allocate)(void*, uint32_t){};
    /// Frees a block. Zero is ignored.
    void (*release)(void*, oa_ref32){};
    /// Returns the bytes of a live block.
    uint8_t* (*bytes)(void*, oa_ref32){};
};

/// Replaces all seven groups of saved settings with independent copies.
///
/// The seven old blocks are freed, seven new ones are made in the order of
/// the record, each with its own operation table, and every byte after the
/// table is copied from the source. Assigning the settings to themselves
/// leaves the groups and their tables untouched.
///
/// @param[in,out] destination the settings to replace
/// @param source the settings to copy, all seven groups present
/// @param tables operation tables for new groups
/// @param store the allocator and the blocks of both sets
/// @return destination
SavedOptionBlocks& ui_copy_saved_options(
    SavedOptionBlocks& destination,
    const SavedOptionBlocks& source,
    const OptionTables& tables,
    const OptionStore& store
);

/// Access to the game list's Name box. The screen owns the control.
/// A missing call ends the program by name when reached.
struct PlayerNameHooks {
    void* context{};
    /// Returns the control's text, or an empty string when it holds no text.
    /// The control keeps the characters until the next edit.
    const char* (*text)(void*){};
    /// Replaces the control's text, puts the caret at the end and clears the
    /// selection. The control takes its own copy before returning.
    void (*set_text)(void*, const char*){};
};

/// Saves or restores the player name in the game list.
///
/// The saved name occupies at most sixteen bytes plus its terminator. On a
/// read, a nonempty launch name takes precedence without changing the saved name.
///
/// @param[in,out] options the player's game preferences
/// @param edit_name the Name box, updated on a read
/// @param override_name the name supplied at launch, empty when absent
/// @param read zero to save, nonzero to load
void ui_read_player_options(
    platform::Options& options,
    const PlayerNameHooks& edit_name,
    std::string_view override_name,
    uint8_t read
);

#pragma pack(push, 1)

/// The four words a host publishes with its session: the last sixteen bytes
/// of the host's player information, laid out and named as
/// KingdomsPlayerInfo has them from its version field on.
struct GameRules {
    uint16_t version{};
    uint8_t stored_mark{};
    char stored_text[OA_KINGDOMS_INFO_TEXT_BYTES]{};
    uint8_t block_after_stored_text[0x2]{};
    uint16_t unit_modulus_low{};
    uint8_t session_flags{};
    uint8_t flags{};
    uint8_t flags_hi{};
};

/// One entry in the session browser, with its unpacked names and instance id.
struct ListedGame {
    char session_name[180]{};
    char game[16]{};
    char host[16]{};
    char map[129]{};
    uint8_t after_map[3]{};
    GameRules description{};
    uint32_t current_players{};
    KingdomsNetGuid instance{};
    uint8_t after_instance[12]{};
};

#pragma pack(pop)

/// Where the published words sit in the player information.
inline constexpr std::size_t game_rules_start = offsetof(KingdomsPlayerInfo, version);

OA_ASSERT_SIZE(GameRules, 16);
static_assert(sizeof(KingdomsPlayerInfo) - game_rules_start == sizeof(GameRules));
static_assert(
    offsetof(GameRules, version) + game_rules_start == offsetof(KingdomsPlayerInfo, version)
);
static_assert(
    offsetof(GameRules, stored_mark) + game_rules_start == offsetof(KingdomsPlayerInfo, stored_mark)
);
static_assert(
    offsetof(GameRules, stored_text) + game_rules_start == offsetof(KingdomsPlayerInfo, stored_text)
);
static_assert(
    offsetof(GameRules, block_after_stored_text) + game_rules_start ==
    offsetof(KingdomsPlayerInfo, block_after_stored_text)
);
static_assert(
    offsetof(GameRules, unit_modulus_low) + game_rules_start ==
    offsetof(KingdomsPlayerInfo, unit_modulus_low)
);
static_assert(
    offsetof(GameRules, session_flags) + game_rules_start ==
    offsetof(KingdomsPlayerInfo, session_flags)
);
static_assert(offsetof(GameRules, flags) + game_rules_start == offsetof(KingdomsPlayerInfo, flags));
static_assert(
    offsetof(GameRules, flags_hi) + game_rules_start == offsetof(KingdomsPlayerInfo, flags_hi)
);

OA_ASSERT_SIZE(ListedGame, OA_KINGDOMS_NET_NAME_ROW_BYTES);
OA_ASSERT_OFFSET(ListedGame, session_name, 0);
OA_ASSERT_OFFSET(ListedGame, game, 0xb4);
OA_ASSERT_OFFSET(ListedGame, host, 0xc4);
OA_ASSERT_OFFSET(ListedGame, map, 0xd4);
OA_ASSERT_OFFSET(ListedGame, after_map, 0x155);
OA_ASSERT_OFFSET(ListedGame, description, 0x158);
OA_ASSERT_OFFSET(ListedGame, current_players, 0x168);
OA_ASSERT_OFFSET(ListedGame, instance, 0x16c);
OA_ASSERT_OFFSET(ListedGame, after_instance, 0x17c);

/// The description allocation holds 100352 bytes, or 256 complete sessions.
using GameDescriptions = std::array<ListedGame, 256>;

#pragma pack(push, 1)

/// The game list screen, 333 bytes, the size every screen that opens it
/// allocates.
struct GameListScreen {
    KingdomsDialog window{};
    uint8_t dialog_fields[40]{};
    oa_ref32 rows{};        ///< the GameList list box, or zero before it is found
    oa_ref32 name_box{};    ///< the Name single-line edit
    oa_ref32 row_file[2]{}; ///< the row template's file and its stream
    uint8_t row_file_state[136]{};
    char address[16]{};      ///< the address the search applies
    oa_ref32 descriptions{}; ///< GameDescriptions, or zero before the first search
};

#pragma pack(pop)

OA_ASSERT_SIZE(GameListScreen, 0x14d);
OA_ASSERT_OFFSET(GameListScreen, window, 0);
OA_ASSERT_OFFSET(GameListScreen, dialog_fields, 0x79);
OA_ASSERT_OFFSET(GameListScreen, rows, 0xa1);
OA_ASSERT_OFFSET(GameListScreen, name_box, 0xa5);
OA_ASSERT_OFFSET(GameListScreen, row_file, 0xa9);
OA_ASSERT_OFFSET(GameListScreen, row_file_state, 0xb1);
OA_ASSERT_OFFSET(GameListScreen, address, 0x139);
OA_ASSERT_OFFSET(GameListScreen, descriptions, 0x149);

/// Action to take when the player dismisses the notice or accepts the question.
enum class GameListReply { none, refresh, connect, launch };

/// Screen services. Each call is required on the paths that reach it.
/// A missing call ends the program with its name.
struct GameListHooks {
    void* context{};
    /// Resolves the screen's nonzero list reference.
    KingdomsListBox& (*list_box)(void*, oa_ref32){};
    /// Resolves the screen's nonzero description reference.
    GameDescriptions& (*descriptions)(void*, oa_ref32){};
    /// Makes the named description block of 100352 bytes and returns its reference.
    oa_ref32 (*allocate_descriptions)(void*){};
    /// Frees a description block.
    void (*release_descriptions)(void*, oa_ref32){};
    /// Shows the search notice and applies the selected address.
    void (*search)(void*, const char*){};
    /// Fills the supplied rows from the game's session and returns the signed count.
    int32_t (*enumerate)(void*, KingdomsGame&, GameDescriptions&, int32_t){};
    /// Removes all items and resets selection, count and scroll position.
    void (*clear)(void*, KingdomsListBox&){};
    /// Loads a fresh group box from the beginning of the row template.
    std::unique_ptr<KingdomsGroupBox> (*load_row)(void*){};
    /// Copies the new row name.
    void (*name_row)(void*, KingdomsGroupBox&, const char*){};
    /// Finds a child by name and optional class, returning null for a missing child.
    KingdomsWindow* (*find)(void*, KingdomsWindow&, const char*, const char*){};
    /// Copies a label and style into one state of a row control.
    void (*state_text)(void*, KingdomsStatic&, int32_t, const char*, int32_t){};
    /// Takes ownership of the row, adds it to the count and lays out the list.
    void (*append)(void*, KingdomsListBox&, std::unique_ptr<KingdomsGroupBox>){};
    /// Selects the indicated zero-based row and brings it into view.
    void (*select)(void*, KingdomsListBox&, int32_t){};
    /// Sets a valid button state, leaving it alone if the state is out of range.
    void (*set_state)(void*, KingdomsButton&, int32_t){};
    /// Replaces a summary caption, copying the text and its style.
    void (*caption)(void*, KingdomsStatic&, const char*, int32_t){};
    /// Returns the language table's value or the key on a miss.
    const char* (*lookup)(void*, const char*){};
    /// Returns the online launch byte, zero when there is no session.
    uint8_t (*online)(void*){};
    /// Tests the current source control's name, case sensitive.
    bool (*named)(void*, oa_ref32, const char*){};
    /// Resolves the local seat's player information for the watch flag.
    KingdomsPlayerInfo& (*player)(void*, oa_ref32){};
    /// Gives keyboard focus to the indicated control.
    void (*focus)(void*, KingdomsWindow*){};
    /// Opens a notice or question with its answer action. Copies the caption.
    void (*notice)(void*, const char*, int32_t, GameListReply){};
    /// Opens the address dialog with the current address.
    void (*ask_address)(void*){};
    /// Returns the cached expansion availability byte.
    uint8_t (*expansion)(void*){};
    /// Opens the password dialog with the selected game's password word.
    void (*ask_password)(void*, uint16_t){};
    /// Clears the launch settings before opening the main menu.
    void (*clear_launch)(void*){};
    /// Returns the byte enabling the disc check before hosting.
    uint8_t (*check_media)(void*){};
    /// Searches for the base disc and returns its drive byte or zero.
    uint8_t (*base_disc)(void*){};
    /// Searches for the expansion disc and returns its drive byte or zero.
    uint8_t (*expansion_disc)(void*){};
    /// Opens the form for a new game.
    void (*host)(void*){};
    /// Sends a button press or release with its message number and coordinates.
    void (*press)(void*, KingdomsButton&, uint32_t, int32_t, int32_t){};
    /// Returns the connection status byte.
    uint8_t (*connected)(void*){};
    /// Opens the online screen in the given mode.
    void (*connect)(void*, int32_t){};
};

/// The game list screen and the services its routines use. The caller
/// supplies the game's wire rules. The list selection indexes the compacted
/// table for as long as the list has items.
struct GameList {
    GameListScreen& screen;
    KingdomsGame& game;
    FrontendBootState& frontend;
    const FrontendBootHooks& menus;
    platform::Options& options;
    const PlayerNameHooks& name;
    const GameListHooks& hooks;
    const oa::netgame::WireRules& wire;
};

/// Copies the four published words of a listed game over the last sixteen
/// bytes of a player information block, leaving the rest of it alone.
///
/// @param[in,out] info block that receives the words
/// @param game entry returned by session enumeration
void ui_copy_game_rules(KingdomsPlayerInfo& info, const ListedGame& game);

/// Checks the join block size and launch mode of a listed game.
///
/// @param info player information holding the game's published words
/// @param hooks source of the local launch mode
/// @return true when both settings match
[[nodiscard]] bool ui_can_join_game(const KingdomsPlayerInfo& info, const GameListHooks& hooks);

/// Rebuilds the session list, keeping games in discovery order.
///
/// @param[in,out] list browser whose first matching game becomes selected
void ui_fill_game_summary(GameList& list);

/// Writes the selected game's names, rules and availability to the browser.
///
/// @param[in,out] list open browser with a list control
void ui_describe_game_rules(GameList& list);

/// Attempts to join the selected session and opens the battle room on success.
///
/// @param[in,out] list browser with a selected session, closed on success
void ui_show_join_error(GameList& list);

/// Handles game searches, joining, hosting and leaving the session browser.
///
/// @param[in,out] list active browser with its menu and session services
/// @param click notification from the source control
void ui_handle_game_list_clicks(GameList& list, const ControlClick& click);

} // namespace oa::kingdoms::ui::frontend::messages
