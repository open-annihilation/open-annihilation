// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room before a network game.
#pragma once

#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/options.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/netgame/transport/dplay.hpp"

#include <cstdint>
#include <span>
#include <sstream>
#include <string_view>

namespace oa::kingdoms::netgame::lobby {

/// Mark stored for a colour no seat holds.
inline constexpr uint8_t colour_free_mark = 10;

/// Names the battle-room routines that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

#pragma pack(push, 1)

/// Password prompt shared by the room and battle lists.
struct PasswordPrompt {
    ui::frontend::screens::HelpDialog dialog{};
    KingdomsStringObject password{};
    oa_ref32 cancel{};
    oa_ref32 accept{};
    oa_ref32 edit{};
    oa_ref32 target{};
    oa_ref32 owner{};
};

/// A battle password prompt also retains the selected listing.
struct BattlePasswordPrompt {
    PasswordPrompt prompt{};
    oa_ref32 listing{};
};

/// A direct connection asks for an address in a single-line edit.
struct AddressDialog {
    ui::frontend::screens::HelpDialog dialog{};
    oa_ref32 edit{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PasswordPrompt, 0xc5);
OA_ASSERT_OFFSET(PasswordPrompt, dialog, 0);
OA_ASSERT_OFFSET(PasswordPrompt, password, 0xa1);
OA_ASSERT_OFFSET(PasswordPrompt, cancel, 0xb1);
OA_ASSERT_OFFSET(PasswordPrompt, accept, 0xb5);
OA_ASSERT_OFFSET(PasswordPrompt, edit, 0xb9);
OA_ASSERT_OFFSET(PasswordPrompt, target, 0xbd);
OA_ASSERT_OFFSET(PasswordPrompt, owner, 0xc1);
OA_ASSERT_SIZE(BattlePasswordPrompt, 0xc9);
OA_ASSERT_OFFSET(BattlePasswordPrompt, prompt, 0);
OA_ASSERT_OFFSET(BattlePasswordPrompt, listing, 0xc5);
OA_ASSERT_SIZE(AddressDialog, 0xa5);
OA_ASSERT_OFFSET(AddressDialog, dialog, 0);
OA_ASSERT_OFFSET(AddressDialog, edit, 0xa1);

/// The screen owner assigns a distinct method table to each dialog.
struct DialogTables {
    oa_ref32 battle{};
    oa_ref32 room{};
    oa_ref32 password{};
    oa_ref32 address{};
    oa_ref32 host{};
};

/// Services the lobby needs from the frontend. A missing call ends the game when reached.
struct BattleRoomHooks {
    void* context{};
    /// Replaces the single edit's text, applying its limit and resetting selection and caret.
    void (*set_edit)(void*, KingdomsSingleEdit&, const char*){};
    /// The campaign catalogue's cached installation check, zero for absent.
    uint8_t (*has_iron_plague)(void*){};
    /// Finds the named dialog on the desktop and returns its live list, or null.
    ui::frontend::messages::GameList* (*find_list)(void*, const char*, const char*){};
    /// Copies the search address into the list screen, including a terminator within 16 bytes.
    void (*set_search_address)(void*, ui::frontend::messages::GameListScreen&, const char*){};
    /// Starts the selected program with its short argument name. The result is ignored.
    void (*start_program)(void*, int32_t, const char*, const char*){};
};

/// Launch settings replace all three saved names only in mode one.
struct HostedNames {
    uint32_t mode{};
    const char* player{};
    const char* game{};
    const char* password{};
};

/// Records and services shared between the connection dialogs and the open game list.
struct BattleRoom {
    KingdomsGame& game;
    ui::frontend::screens::ScreenMenuState& menu;
    const ui::frontend::screens::ScreenHooks& screens;
    const ui::gui::DesktopRecords& desktop;
    platform::Options& options;
    const BattleRoomHooks& hooks;
    DialogTables tables{};
    HostedNames launch{};
    char address[16]{};
};

/// Opens the password prompt for a selected battle.
///
/// @param[out] form prompt and controls
/// @param battle battle reference
/// @param listing selected listing
/// @param owner requesting window
/// @param[in,out] room frontend and control store
/// @return the opened prompt
BattlePasswordPrompt& net_open_battle_password(
    BattlePasswordPrompt& form, oa_ref32 battle, oa_ref32 listing, oa_ref32 owner, BattleRoom& room
);

/// Opens the password prompt for a chat room.
///
/// @param[out] form prompt and controls
/// @param target room reference
/// @param owner requesting window
/// @param[in,out] room frontend and control store
/// @return the opened prompt
PasswordPrompt&
net_open_room_password(PasswordPrompt& form, oa_ref32 target, oa_ref32 owner, BattleRoom& room);

/// Opens the direct connection password prompt and keeps the game's password code.
///
/// @param[out] form prompt and edit
/// @param code the selected game's password code
/// @param[in,out] room frontend and control store
/// @return the opened prompt
ui::frontend::PasswordDialog&
net_open_tcp_password(ui::frontend::PasswordDialog& form, uint16_t code, BattleRoom& room);

/// Opens the address dialog with the last saved address.
///
/// @param[out] form dialog and address edit
/// @param[in,out] room frontend and saved address
/// @return the opened dialog
AddressDialog& net_ask_tcpip_address(AddressDialog& form, BattleRoom& room);

/// Exchanges the direct connection address with the saved game options.
///
/// @param[in,out] form holds the edit reference
/// @param load true to display the saved address, false to remember the edit
/// @param[in,out] room current address and options
void net_store_game_address(AddressDialog& form, bool load, BattleRoom& room);

/// Handles Ok, Cancel and unrelated clicks on the address dialog.
///
/// @param[in,out] form closes after accepting or cancelling
/// @param click the source control
/// @param[in,out] room saved options and game list
void net_store_tcpip_address(
    AddressDialog& form, const ui::frontend::messages::ControlClick& click, BattleRoom& room
);

/// Refreshes SelectGame under the text lock when the dialog is present.
///
/// @param[in,out] room current address and game list
void net_open_select_game(BattleRoom& room);

/// Refreshes the game list after an affirmative response.
///
/// @param reply full dialog result
/// @param[in,out] room current address and game list
void net_confirm_select_game(uint32_t reply, BattleRoom& room);

/// Starts the external match launcher and leaves the frontend on acceptance.
///
/// @param reply full dialog result
/// @param[in,out] room frontend and game list
/// @param exit services for leaving the current game
void net_launch_zone_match(
    uint32_t reply, BattleRoom& room, const ui::frontend::OptionsHooks& exit
);

/// Opens and centres the host dialog, then reads its saved options.
///
/// @param[out] form host dialog and control references
/// @param[in,out] room frontend and options
/// @return the opened form
ui::frontend::HostForm& net_build_host_form(ui::frontend::HostForm& form, BattleRoom& room);

/// Exchanges host names, password and the optional Creon setting with saved options.
///
/// @param[in,out] form host dialog and control references
/// @param load true to display saved or launch settings, false to store edits
/// @param[in,out] room options, launch settings and controls
void net_read_hosted_options(ui::frontend::HostForm& form, bool load, BattleRoom& room);

/// Appends one advertised game to the browser's list, preserving the raw name.
///
/// @param[in,out] session session tracking the number of populated rows
/// @param rows storage resolved from the session's name table
/// @param description published session identity, player limit and rules
/// @param name text resolved from the description's name slot
/// @param flags enumeration status, with bit zero marking the end of the list
/// @return zero at the end of the list, one after appending a game
/// @quirk Each length counts bytes, so names may include spaces. If a length
///        cannot be read, the previous length still positions the terminator.
[[nodiscard]] int32_t net_on_enumerate_sessions(
    KingdomsNetSession& session,
    std::span<ui::frontend::messages::ListedGame> rows,
    const oa::netgame::SessionDesc& description,
    std::string_view name,
    uint32_t flags
);

#pragma pack(push, 1)

/// The sentinel nodes of the battle menu's named player lists.
struct BattleListNode {
    oa_ref32 left{};
    oa_ref32 parent{};
    oa_ref32 right{};
    uint8_t entry[20]{};
    uint8_t black{};
    uint8_t leaf{};
    uint8_t padding[2]{};
};

/// The empty tree has separate end and leaf nodes.
struct BattleLists {
    uint8_t lead{};
    uint8_t key_lead{};
    uint8_t padding[2]{};
    oa_ref32 head{};
    oa_ref32 nil{};
    uint8_t compare{};
    uint8_t after_compare[3]{};
    uint32_t count{};
};

/// The battle screen through the two player selections. Chat text itself
/// lives in the menu owner's stream, outside the saved window fields.
struct BattleRoomMenu {
    ui::frontend::screens::HelpPrefix panel{};
    oa_ref32 strings{};
    ui::frontend::PointerList sounds{};
    ui::frontend::PointerList pictures{};
    uint8_t before_options{};
    ui::frontend::MatchOptionRow options{};
    int32_t mode{};
    uint8_t list_live{};
    uint8_t list_quiet{};
    uint8_t stopped{};
    BattleLists lists{};
    oa_ref32 slider{};
    oa_ref32 chat{};
    oa_ref32 people{};
    oa_ref32 private_chat{};
    uint8_t gathering{};
    uint8_t reserved_for_stream[144]{};
    oa_ref32 selected_player{};
    oa_ref32 private_recipient{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BattleListNode, 36);
OA_ASSERT_OFFSET(BattleListNode, left, 0);
OA_ASSERT_OFFSET(BattleListNode, parent, 4);
OA_ASSERT_OFFSET(BattleListNode, right, 8);
OA_ASSERT_OFFSET(BattleListNode, entry, 12);
OA_ASSERT_OFFSET(BattleListNode, black, 32);
OA_ASSERT_OFFSET(BattleListNode, leaf, 33);
OA_ASSERT_OFFSET(BattleListNode, padding, 34);
OA_ASSERT_SIZE(BattleLists, 20);
OA_ASSERT_OFFSET(BattleLists, lead, 0);
OA_ASSERT_OFFSET(BattleLists, key_lead, 1);
OA_ASSERT_OFFSET(BattleLists, padding, 2);
OA_ASSERT_OFFSET(BattleLists, head, 4);
OA_ASSERT_OFFSET(BattleLists, nil, 8);
OA_ASSERT_OFFSET(BattleLists, compare, 12);
OA_ASSERT_OFFSET(BattleLists, after_compare, 13);
OA_ASSERT_OFFSET(BattleLists, count, 16);
OA_ASSERT_SIZE(BattleRoomMenu, 0x1b4);
OA_ASSERT_OFFSET(BattleRoomMenu, panel, 0);
OA_ASSERT_OFFSET(BattleRoomMenu, strings, 0x99);
OA_ASSERT_OFFSET(BattleRoomMenu, sounds, 0x9d);
OA_ASSERT_OFFSET(BattleRoomMenu, pictures, 0xad);
OA_ASSERT_OFFSET(BattleRoomMenu, before_options, 0xbd);
OA_ASSERT_OFFSET(BattleRoomMenu, options, 0xbe);
OA_ASSERT_OFFSET(BattleRoomMenu, mode, 0xf0);
OA_ASSERT_OFFSET(BattleRoomMenu, list_live, 0xf4);
OA_ASSERT_OFFSET(BattleRoomMenu, list_quiet, 0xf5);
OA_ASSERT_OFFSET(BattleRoomMenu, stopped, 0xf6);
OA_ASSERT_OFFSET(BattleRoomMenu, lists, 0xf7);
OA_ASSERT_OFFSET(BattleRoomMenu, slider, 0x10b);
OA_ASSERT_OFFSET(BattleRoomMenu, chat, 0x10f);
OA_ASSERT_OFFSET(BattleRoomMenu, people, 0x113);
OA_ASSERT_OFFSET(BattleRoomMenu, private_chat, 0x117);
OA_ASSERT_OFFSET(BattleRoomMenu, gathering, 0x11b);
OA_ASSERT_OFFSET(BattleRoomMenu, reserved_for_stream, 0x11c);
OA_ASSERT_OFFSET(BattleRoomMenu, selected_player, 0x1ac);
OA_ASSERT_OFFSET(BattleRoomMenu, private_recipient, 0x1b0);

/// The screen and list services share the window owner's reference store.
/// A missing call ends the program on the path that needs it.
struct BattleMenuHooks {
    void* context{};
    /// Initialises the allocated string list and returns its full reference.
    oa_ref32 (*init_strings)(void*, oa_ref32 storage){};
    /// Builds an online player list in the given storage and returns its full reference.
    oa_ref32 (*init_people)(void*, oa_ref32 storage, uint8_t mode){};
    /// Applies saved settings and writes the template for subsequent chat lines.
    void (*fill_options)(void*, BattleRoomMenu& menu, std::iostream& chat){};
    /// Menu method table installed before loading the screen.
    oa_ref32 menu_calls{};
    ui::frontend::screens::ScreenHooks screens{};
    ui::gui::DesktopRecords desktop{};
    ui::gui::RoomListHooks controls{};
    ui::gui::SliderListHooks brushes{};
};

/// Live menu state. The chat stream receives the template for each new message.
struct BattleMenuState {
    BattleRoomMenu* current{};
    BattleLists* active_lists{};
    std::stringstream chat{};
    ui::frontend::screens::ScreenMenuState screens{};
};

/// Opens the appropriate battle screen and fills its game options.
///
/// @param[in,out] menu new battle room
/// @param mode zero for skirmish, otherwise a network game
/// @param service low byte enables online chat, high byte marks the two lists
/// @param[in,out] state live screen, player lists and chat template
/// @param hooks screen loader, window store and chat controls
/// @return the same menu
/// @quirk A zero mode always chooses the skirmish file, even if chat is requested.
BattleRoomMenu& boneyards_open_battlemenumulti(
    BattleRoomMenu& menu,
    int32_t mode,
    uint32_t service,
    BattleMenuState& state,
    const BattleMenuHooks& hooks
);

} // namespace oa::kingdoms::netgame::lobby
