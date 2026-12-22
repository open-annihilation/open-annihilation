// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Multiplayer lobby: mission keys, the seven option children, the password
// and host forms, the play and battle screens, the map choice, the match
// option pictures, and the campaign book pages.
#pragma once

#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/frontend/objects.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

// The lobby's blocks live in the owner store (`messages::OptionStore`): it
// issues each reference, resolves it and releases it. A control's
// reference resolves to its record, which starts with the window. A
// string's character word is its block's reference plus one: the block's
// first byte is the share count and the characters follow it. A vector's
// end is its block's reference plus four bytes per entry.

#pragma pack(push, 1)

/// Vector of references as the core declares it: a leading byte, then begin,
/// end and capacity. Packed, as the battle menu holds it at an odd offset.
struct PointerList {
    uint8_t lead{};
    uint8_t padding[3]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 capacity{};
};

/// Seven option children, each the reference of its block.
///
/// The first word of each child is its method table. This routine knows the
/// kind from the slot, because the seven sizes are fixed, and the owner
/// supplies the table. A null child faults in the program. This routine ends
/// the program.
struct SevenChildren {
    oa_ref32 child[7]{};
};

/// A book node as the lobby reads it: unit 02's node, then the word the
/// mission-count line writes. That word belongs to the book node's owner and
/// waits there.
struct LobbyBookNode {
    profiles::BookNode node{};
    int32_t mission_total{};
};

/// A mission node as the lobby reads it: unit 02's node, then the mission's
/// index. That word belongs to the mission node's owner and waits there.
struct LobbyMissionNode {
    profiles::MissionNode node{};
    int32_t mission_index{};
};

#pragma pack(pop)

/// Typed line on the book.
///
/// `text` is the string object. `primed` stands in for the global flag that
/// the book's owner keeps: bit 0 means the line already holds `xxxxxx`.
struct CheatLine {
    KingdomsStringObject text{};
    uint8_t primed{};
};

#pragma pack(push, 1)

/// Password dialog. `edit` is a single-line edit. Its text is the string
/// object on that edit. `stored_code` is the stored word.
struct PasswordDialog {
    KingdomsWindow window{};
    uint8_t carried[0xb1 - 0x79]{};
    oa_ref32 edit{};
    uint16_t stored_code{};
};

/// Host form. `player_name`, `game_name`, `third_line` and `side` are the
/// line and page references.
struct HostForm {
    KingdomsWindow window{};
    uint8_t carried[0xa1 - 0x79]{};
    oa_ref32 player_name{};
    oa_ref32 game_name{};
    oa_ref32 third_line{};
    oa_ref32 side{};
};

/// Select-game screen. `game_list` and `name_edit` are the list and the name
/// line. `extra` is the extra block.
struct SelectGame {
    KingdomsWindow window{};
    uint8_t carried_to_list[0xa1 - 0x79]{};
    oa_ref32 game_list{};
    oa_ref32 name_edit{};
    uint8_t carried_to_address[0x139 - 0xa9]{};
    char search_address[16]{}; ///< Empty for a subnet search.
    oa_ref32 extra{};
};

/// Battle menu. `title` and `subtitle` are the string objects. `block` is the
/// extra block, `sounds` and `pictures` are the lists, and `mode` is the
/// menu mode.
struct BattleMenuScreen {
    KingdomsWindow window{};
    KingdomsStringObject title{};
    KingdomsStringObject subtitle{};
    oa_ref32 block{};
    PointerList sounds{};
    PointerList pictures{};
    uint8_t carried_to_mode[0xf0 - 0xbd]{};
    int32_t mode{};
    uint8_t list_live{};
    uint8_t list_quiet{};
};

/// Player screen. The handler finds its controls and closes the window.
struct PlayerScreen {
    KingdomsWindow window{};
};

/// Book screen. `title` and `subtitle` are the string objects. `pending` is
/// the byte after the subtitle. `mode` is the word after that byte.
struct BookScreen {
    KingdomsWindow window{};
    KingdomsStringObject title{};
    KingdomsStringObject subtitle{};
    uint8_t pending{};
    int32_t mode{};
};

/// Main menu. The key handler does not read past the window.
struct MenuScreen {
    KingdomsWindow window{};
};

/// Twelve option controls, then `live` and `held`.
///
/// Each picture word is a reference. The owner knows which control it is.
struct MatchOptionRow {
    oa_ref32 picture[12]{};
    uint8_t live{};
    uint8_t held{};
};

/// Session fields the lobby reads. The gaps are carried and not named.
struct FrontendSession {
    uint8_t before_flag[0x2c]{};
    uint8_t carried_flag{};
    uint8_t before_joined[0x10]{};
    uint8_t joined{};
    uint8_t before_title[5]{};
    char title[0x24]{};
    uint8_t title_stop{};
    uint8_t before_mode[5]{};
    int32_t mode{};
    uint8_t before_player[4]{};
    char player[0x20]{};
    uint32_t token{};
    uint8_t before_list[0x10]{};
    int32_t list_open{};
    uint32_t list_id{};
};

/// Mission setup written from the join keys. The gap after `location` is
/// not written. The last byte is the creon race flag.
struct FrontendMissionSetup {
    int32_t from_service{};
    int32_t creator{};
    int32_t ready{};
    int32_t player_limit{};
    int32_t reserved_a{};
    int32_t reserved_b{};
    char source_name[0x10]{};
    char host_text[0x40]{};
    char mission_name[0x40]{};
    char map_text[0x20]{};
    char player_name[0x20]{};
    char game_name[0x40]{};
    int32_t lock_options{};
    int32_t max_units{};
    int32_t on_death{};
    int32_t line_of_sight{};
    int32_t cheats{};
    int32_t location{};
    int32_t carried_after_location{};
    int32_t watching{};
    int32_t tournament{};
    int32_t kingdom{};
    int32_t team{};
    int32_t marked{};
    int32_t map_revealed{};
    uint8_t game_kind{};
    uint8_t race_ar{};
    uint8_t race_ta{};
    uint8_t race_ve{};
    uint8_t race_zh{};
    uint8_t race_cr{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PointerList, 0x10);
OA_ASSERT_OFFSET(PointerList, lead, 0);
OA_ASSERT_OFFSET(PointerList, begin, 4);
OA_ASSERT_OFFSET(PointerList, end, 8);
OA_ASSERT_OFFSET(PointerList, capacity, 12);
OA_ASSERT_SIZE(SevenChildren, 0x1c);
OA_ASSERT_OFFSET(SevenChildren, child, 0);
OA_ASSERT_SIZE(LobbyBookNode, 0x2c);
OA_ASSERT_OFFSET(LobbyBookNode, node.book, 8);
OA_ASSERT_OFFSET(LobbyBookNode, node.book.sentinel, 0x1c);
OA_ASSERT_OFFSET(LobbyBookNode, node.book.count, 0x20);
OA_ASSERT_OFFSET(LobbyBookNode, node.book.current, 0x24);
OA_ASSERT_OFFSET(LobbyBookNode, mission_total, 0x28);
OA_ASSERT_SIZE(LobbyMissionNode, 0x1c);
OA_ASSERT_OFFSET(LobbyMissionNode, node.name, 8);
OA_ASSERT_OFFSET(LobbyMissionNode, mission_index, 0x18);
OA_ASSERT_OFFSET(PasswordDialog, window.close, 0x17);
OA_ASSERT_OFFSET(PasswordDialog, edit, 0xb1);
OA_ASSERT_OFFSET(PasswordDialog, stored_code, 0xb5);
OA_ASSERT_SIZE(HostForm, 0xb1);
OA_ASSERT_OFFSET(HostForm, window.close, 0x17);
OA_ASSERT_OFFSET(HostForm, player_name, 0xa1);
OA_ASSERT_OFFSET(HostForm, game_name, 0xa5);
OA_ASSERT_OFFSET(HostForm, third_line, 0xa9);
OA_ASSERT_OFFSET(HostForm, side, 0xad);
OA_ASSERT_SIZE(SelectGame, 0x14d);
OA_ASSERT_OFFSET(SelectGame, window.close, 0x17);
OA_ASSERT_OFFSET(SelectGame, game_list, 0xa1);
OA_ASSERT_OFFSET(SelectGame, name_edit, 0xa5);
OA_ASSERT_OFFSET(SelectGame, carried_to_address, 0xa9);
OA_ASSERT_OFFSET(SelectGame, search_address, 0x139);
OA_ASSERT_OFFSET(SelectGame, extra, 0x149);
OA_ASSERT_OFFSET(BattleMenuScreen, title, 0x79);
OA_ASSERT_OFFSET(BattleMenuScreen, title.characters, 0x7d);
OA_ASSERT_OFFSET(BattleMenuScreen, subtitle, 0x89);
OA_ASSERT_OFFSET(BattleMenuScreen, subtitle.characters, 0x8d);
OA_ASSERT_OFFSET(BattleMenuScreen, block, 0x99);
OA_ASSERT_OFFSET(BattleMenuScreen, sounds, 0x9d);
OA_ASSERT_OFFSET(BattleMenuScreen, sounds.begin, 0xa1);
OA_ASSERT_OFFSET(BattleMenuScreen, pictures, 0xad);
OA_ASSERT_OFFSET(BattleMenuScreen, pictures.begin, 0xb1);
OA_ASSERT_OFFSET(BattleMenuScreen, mode, 0xf0);
OA_ASSERT_OFFSET(BattleMenuScreen, list_live, 0xf4);
OA_ASSERT_OFFSET(BattleMenuScreen, list_quiet, 0xf5);
OA_ASSERT_OFFSET(PlayerScreen, window.close, 0x17);
OA_ASSERT_OFFSET(BookScreen, title, 0x79);
OA_ASSERT_OFFSET(BookScreen, title.characters, 0x7d);
OA_ASSERT_OFFSET(BookScreen, subtitle, 0x89);
OA_ASSERT_OFFSET(BookScreen, pending, 0x99);
OA_ASSERT_OFFSET(BookScreen, mode, 0x9a);
OA_ASSERT_OFFSET(MenuScreen, window.close, 0x17);
OA_ASSERT_OFFSET(MatchOptionRow, live, 0x30);
OA_ASSERT_OFFSET(MatchOptionRow, held, 0x31);
OA_ASSERT_OFFSET(FrontendSession, carried_flag, 0x2c);
OA_ASSERT_OFFSET(FrontendSession, joined, 0x3d);
OA_ASSERT_OFFSET(FrontendSession, title, 0x43);
OA_ASSERT_OFFSET(FrontendSession, title_stop, 0x67);
OA_ASSERT_OFFSET(FrontendSession, mode, 0x6d);
OA_ASSERT_OFFSET(FrontendSession, player, 0x75);
OA_ASSERT_OFFSET(FrontendSession, token, 0x95);
OA_ASSERT_OFFSET(FrontendSession, list_open, 0xa9);
OA_ASSERT_OFFSET(FrontendSession, list_id, 0xad);
OA_ASSERT_SIZE(FrontendMissionSetup, 0x162);
OA_ASSERT_OFFSET(FrontendMissionSetup, source_name, 0x18);
OA_ASSERT_OFFSET(FrontendMissionSetup, game_kind, 0x15c);
OA_ASSERT_OFFSET(FrontendMissionSetup, race_cr, 0x161);

/// Calls the mission-key reader does not make itself.
///
/// An unset call ends the program and names the call. The number and text
/// reads are the registry. The expansion check is the install. Disconnect,
/// notify, bind and leave are the network session. The notice and the menu
/// file are the dialog layer. The line lookup is the text table. The
/// skirmish choice is the lobby. The notice and the menu are blocks of
/// `store`, and the calls receive their references.
struct MissionKeyHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint8_t (*read_number)(void* context, oa_ref32 bag, const char* key, int32_t* value) = nullptr;
    uint8_t (*read_wide)(void* context, oa_ref32 bag, const char* key, int32_t* value) = nullptr;
    uint8_t (*read_text)(void* context, oa_ref32 bag, const char* key, const char** text) = nullptr;
    uint8_t (*expansion_ready)(void* context) = nullptr;
    void (*disconnect)(void* context) = nullptr;
    void (*notify_session)(void* context, uint32_t list_id, const char* title) = nullptr;
    const char* (*lookup_line)(void* context, const char* key) = nullptr;
    void (*show_notice)(
        void* context,
        oa_ref32 notice,
        const char* text,
        int32_t mode,
        int32_t a,
        int32_t b,
        int32_t c
    ) = nullptr;
    void (*open_menu_file)(void* context, oa_ref32 menu, const char* file, int32_t mode) = nullptr;
    void (*choose_skirmish)(void* context, oa_ref32 menu) = nullptr;
    void (*bind_list)(void* context, int32_t list_open, uint32_t token) = nullptr;
    void (*bind_leave)(void* context, uint32_t list_id) = nullptr;
};

/// Calls each option child makes. The owner binds them.
///
/// The children are blocks of `store`. `method_table` returns the table this
/// routine stores as the child's first word; it receives the slot because the
/// slot says the kind. `signal` is method-table slot 1 and receives the child.
struct SevenChildHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint32_t (*method_table)(void* context, int32_t slot) = nullptr;
    void (*signal)(void* context, oa_ref32 child, int32_t flag, int32_t zero) = nullptr;
};

/// Calls the password dialog does not make itself.
///
/// Name comparison and the find are the gui. The code is the password
/// routine. The line and the message box are the text table and the dialog
/// layer. Join is the lobby. The hit control, the edit, its text and the
/// message box are resolved or allocated through `store`.
struct PasswordHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint8_t (*named)(void* context, const KingdomsWindow& window, const char* name) = nullptr;
    uint32_t (*password_code)(void* context, const char* text) = nullptr;
    const char* (*lookup_line)(void* context, const char* key) = nullptr;
    void (*show_line)(
        void* context,
        oa_ref32 box,
        KingdomsMesgBox& record,
        const char* text,
        int32_t mode,
        int32_t flag
    ) = nullptr;
    KingdomsWindow* (*find_dialog)(void* context, const char* name, const char* kind) = nullptr;
    void (*join_game)(void* context, KingdomsWindow* dialog) = nullptr;
};

/// Calls that build the internet-play dialog.
///
/// File open, find, template, layout, tint and focus are the gui. The
/// direct-play query is the network. Highlight read and write are the
/// registry. Notices and the promo are the dialog layer. Host arming is
/// the network lobby. `find_widget` returns the reference this screen stores.
/// The template box is resolved through `store`, and the host form, the
/// notice and the promo are blocks of it.
struct PlayDialogHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    void (*open_file)(void* context, const char* file, int32_t a, int32_t b, int32_t c) = nullptr;
    void (*prepare)(void* context, int32_t kind) = nullptr;
    oa_ref32 (*find_widget)(void* context, const char* name, const char* kind) = nullptr;
    void (*read_template)(void* context, SelectGame* screen, KingdomsWindow* box) = nullptr;
    void (*lay_out)(void* context, KingdomsWindow* box) = nullptr;
    void (*mark_list)(void* context, SelectGame* screen, int32_t flag) = nullptr;
    void (*tint_back)(void* context, int32_t red, int32_t green, int32_t blue, int32_t alpha) =
        nullptr;
    void (*tint_front)(void* context, int32_t red, int32_t green, int32_t blue, int32_t alpha) =
        nullptr;
    void (*apply_name)(void* context, SelectGame* screen, const char* text) = nullptr;
    void (*arm_host)(void* context) = nullptr;
    void (*bind_host)(void* context) = nullptr;
    void (*publish_game)(void* context, const char* name) = nullptr;
    void (*open_host_form)(void* context, oa_ref32 form) = nullptr;
    void (*refresh_games)(void* context, SelectGame* screen) = nullptr;
    uint8_t (*directplay_current)(void* context) = nullptr;
    void (*show_notice)(
        void* context,
        oa_ref32 notice,
        const char* text,
        int32_t mode,
        int32_t a,
        int32_t b,
        int32_t c
    ) = nullptr;
    void (*read_highlight)(void* context, const char* name, char* buffer, int32_t bytes) = nullptr;
    void (*write_highlight)(void* context, const char* path, const char* name, const char* text) =
        nullptr;
    void (*show_promo)(
        void* context,
        oa_ref32 promo,
        const char* text,
        int32_t x,
        int32_t y,
        int32_t z,
        int32_t mode,
        int32_t flag
    ) = nullptr;
};

/// Calls shared by the screen releases.
///
/// Find, focus and close are the gui. The extra block release is the heap
/// helper used by the select-game screen. The panel release is the panel.
/// `release_item` destroys one entry of a vector. Blocks, string characters
/// and vector blocks are resolved and released through `store`, and the
/// follow-up screen is a block of it.
struct ScreenHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    void (*release_extra)(void* context, oa_ref32 block) = nullptr;
    void (*close_dialog)(void* context, KingdomsWindow& screen) = nullptr;
    KingdomsWindow* (*find_label)(void* context, const char* label, const char* kind) = nullptr;
    void (*focus_widget)(void* context, KingdomsWindow* widget) = nullptr;
    void (*release_panel)(void* context, KingdomsWindow& screen) = nullptr;
    KingdomsWindow* (*find_dialog)(void* context, const char* name, const char* kind) = nullptr;
    void (*open_follow)(void* context, oa_ref32 screen, int32_t flag) = nullptr;
    void (*release_item)(void* context, oa_ref32 item) = nullptr;
};

/// Calls the host form does not make itself.
///
/// Name comparison, find and focus are the gui. The line lookup and the
/// message box are the text table and the dialog layer. Closing the select
/// dialog and leaving the lobby are the lobby. The hit control, the lines,
/// the side page and their text are resolved through `store`, and the
/// message box and the room are blocks of it.
struct HostFormHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint8_t (*named)(void* context, const KingdomsWindow& window, const char* name) = nullptr;
    KingdomsWindow* (*find_widget)(void* context, const char* name, const char* kind) = nullptr;
    void (*focus_widget)(void* context, KingdomsWindow* widget) = nullptr;
    const char* (*lookup_line)(void* context, const char* key) = nullptr;
    void (*show_line)(
        void* context,
        oa_ref32 box,
        KingdomsMesgBox& record,
        const char* text,
        int32_t mode,
        int32_t flag
    ) = nullptr;
    void (*close_select)(void* context, int32_t flag) = nullptr;
    KingdomsWindow* (*find_dialog)(void* context, const char* name, const char* kind) = nullptr;
    void (*leave_lobby)(void* context) = nullptr;
    uint8_t (*expansion_ready)(void* context) = nullptr;
    void (*register_player)(
        void* context, const char* player, const char* game, const char* third, int32_t crusade
    ) = nullptr;
    void (*open_room)(void* context, oa_ref32 room, int32_t mode, int32_t flag) = nullptr;
};

/// Calls that leave a battle menu. Lock, hide and unlock are the screen
/// runtime. Find and release are the gui. Disconnect, notify and the mode
/// screen are the network. The mode screen and the select-game screen are
/// blocks of `play.store`.
struct BattleLeaveHooks {
    void* context = nullptr;
    void (*lock_screen)(void* context) = nullptr;
    void (*hide_layer)(void* context) = nullptr;
    void (*unlock_screen)(void* context) = nullptr;
    KingdomsWindow* (*find_dialog)(void* context, const char* name, const char* kind) = nullptr;
    void (*release_widget)(void* context, KingdomsWindow* widget) = nullptr;
    void (*destroy_widget)(void* context, KingdomsWindow* widget, int32_t flag) = nullptr;
    void (*disconnect)(void* context) = nullptr;
    void (*notify_session)(void* context, uint32_t list_id, const char* title) = nullptr;
    void (*open_mode)(void* context, oa_ref32 screen, uint8_t flag, int32_t mode) = nullptr;
    uint8_t directplay_warn = 0;
    int32_t from_service = 0;
    int32_t creator = 0;
    const char* game_name = nullptr;
    const char* blank = nullptr;
    PlayDialogHooks play{};
};

/// Calls the battle-menu release does not make itself.
///
/// The list bind is the network session. The options write is the settings
/// object. The block and menu releases are the dialog layer. The panel
/// release is the panel. `release_item` destroys one entry of a list. The
/// block, the lists' blocks and the lines' characters are resolved and
/// released through `store`.
struct BattleDestroyHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    void (*bind_list)(void* context, int32_t list_open, uint32_t token) = nullptr;
    void (*write_options)(void* context, int32_t flag, const char* section) = nullptr;
    void (*release_block)(void* context, oa_ref32 block) = nullptr;
    void (*release_menu)(void* context) = nullptr;
    void (*release_panel)(void* context, BattleMenuScreen* screen) = nullptr;
    void (*release_item)(void* context, oa_ref32 item) = nullptr;
};

/// Calls the map choice does not make itself. Name comparison is the gui.
/// Taking a map and confirming it are the mission loader. Refresh is the list.
/// The hit control is resolved through `store`.
struct MapChoiceHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint8_t (*named)(void* context, const KingdomsWindow& window, const char* name) = nullptr;
    void (*take_map)(void* context, oa_ref32 name) = nullptr;
    void (*confirm_map)(void* context) = nullptr;
    void (*refresh_maps)(void* context, profiles::MapChooser* menu) = nullptr;
};

/// Calls that paint the match-option row.
///
/// Picture, range, position and caption are the gui. The cheat picture is
/// the settings helper: this routine does not decide it. Each picture
/// reference is resolved through `store`. The owner knows whether that
/// control is a slider.
struct MatchOptionHooks {
    void* context = nullptr;
    /// The highest unit limit the slider offers, which is the unit limit in
    /// Settings. Zero draws the original game's own span, which grows with
    /// Slow Game.
    int32_t unit_ceiling{};
    messages::OptionStore store{};
    void (*set_state)(void* context, KingdomsWindow& widget, int32_t state) = nullptr;
    uint8_t (*cheat_picture)(
        void* context,
        const oa::kingdoms::KingdomsMatchSettings* settings,
        const int32_t* mission_mark
    ) = nullptr;
    void (*set_range)(void* context, KingdomsWindow& slider, int32_t range) = nullptr;
    void (*set_position)(void* context, KingdomsWindow& slider, int32_t position) = nullptr;
    void (*set_caption)(void* context, KingdomsWindow& caption, const char* text, int32_t flag) =
        nullptr;
};

/// Calls the key handlers do not make themselves.
///
/// Enter and escape are the shared key handler. Exit registration is the
/// runtime helper that stores it. A line that cannot grow reports through
/// `text_too_long`. The line's characters are allocated, resolved and
/// released through `store`.
struct KeyHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint8_t (*enter_or_escape)(
        void* context, KingdomsWindow& screen, const messages::ControlClick* event
    ) = nullptr;
    void (*on_exit)(void* context) = nullptr;
    void (*text_too_long)(void* context) = nullptr;
};

/// Calls that update the player OK button. Find and the kind check are the
/// gui. The picture state is the gui. Each find returns the core record. The
/// edit's text is resolved through `store`.
struct PlayerEditHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    KingdomsWindow* (*find_widget)(
        void* context, PlayerScreen* screen, const char* name, const char* kind
    ) = nullptr;
    KingdomsWindow* (*as_kind)(void* context, KingdomsWindow* widget, const char* kind) = nullptr;
    void (*set_state)(void* context, KingdomsWindow& widget, int32_t state) = nullptr;
};

/// Calls that refresh the book pages.
///
/// Several-books is the campaign book. Apply, section open, the favorite
/// reads and section close are the profile store. The line lookup is the
/// text table. The page buttons are the gui. The book and the mission are
/// read from the profile in the routine, through `store`, and the player
/// screens are blocks of it.
struct PageHooks {
    void* context = nullptr;
    messages::OptionStore store{};
    uint8_t (*several_books)(void* context) = nullptr;
    void (*apply_page)(void* context, const char* name, const char* looked_up) = nullptr;
    const char* (*lookup_line)(void* context, const char* key) = nullptr;
    void (*open_player)(void* context, oa_ref32 screen) = nullptr;
    void (*open_section)(void* context, int32_t mode, const char* section) = nullptr;
    void (*read_favorite)(
        void* context, const char* key, char* buffer, int32_t bytes, const char* blank
    ) = nullptr;
    void (*open_player_campaign)(
        void* context, oa_ref32 screen, const char* user, const char* campaign
    ) = nullptr;
    void (*close_section)(void* context) = nullptr;
    KingdomsWindow* (*find_widget)(
        void* context, BookScreen* screen, const char* name, const char* kind
    ) = nullptr;
    int32_t (*set_state)(void* context, KingdomsWindow& widget, int32_t state) = nullptr;
};

namespace lobby {

/// Names of lobby routines that have no body yet. Empty once each body exists.
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace lobby

/// Reads the join keys into `setup`. A null `desk` returns at once.
///
/// Failure shows one notice and returns. The fifth-race value, when set and
/// the expansion is absent, disconnects and shows the expansion line.
/// A set house flag parses `map_races_allowed` and then skips a kingdom whose
/// race is still allowed.
///
/// @param session session title, player and list
/// @param desk gathering screen; null returns at once
/// @param setup mission setup that receives the keys
/// @param area area title copied into the session
/// @param host host text
/// @param game game text
/// @param map map text
/// @param failure failure code, or 0 to continue
/// @param bag reference of the bag passed to each key read
/// @param blank text used when the mission name is empty
/// @param hooks calls this routine does not make itself
void ui_read_frontend_mission_keys(
    FrontendSession& session,
    objects::GatheringScreen* desk,
    FrontendMissionSetup& setup,
    const char* area,
    const char* host,
    const char* game,
    const char* map,
    int32_t failure,
    oa_ref32 bag,
    const char* blank,
    const MissionKeyHooks& hooks
);

/// Allocates the seven option children and signals each one with 1.
///
/// Each child is a block of the store. A null child ends the program. The
/// first word of each child is the method table from `method_table`.
///
/// @param parent parent that stores the seven slots
/// @param hooks method table and signal call
/// @return `parent`
SevenChildren* ui_create_seven_children(SevenChildren& parent, const SevenChildHooks& hooks);

/// Signals each child with 0, then releases the seven blocks.
///
/// A null child ends the program.
///
/// @param parent parent whose slots are freed
/// @param hooks signal call
void ui_free_seven_children(SevenChildren& parent, const SevenChildHooks& hooks);

/// Signals each of the seven children with 1 and 0.
///
/// A null child ends the program. The signal receives the child.
///
/// @param parent parent whose slots are signalled
/// @param hooks signal call
void ui_signal_seven_children(SevenChildren& parent, const SevenChildHooks& hooks);

/// Signals each of the seven children with 0 and 0.
///
/// A null child ends the program. The signal receives the child.
///
/// @param parent parent whose slots are signalled
/// @param hooks signal call
void ui_clear_seven_children(SevenChildren& parent, const SevenChildHooks& hooks);

/// Handles Cancel and Ok on the password dialog.
///
/// The typed code is sign-extended from 16 bits and the stored code is
/// zero-extended. A stored code of 0x8000 or more is always refused.
/// The edit's text is read through a copy: a share count below 0xfe is
/// shared and left as it was, and a higher count is copied into a block of
/// the store that is released afterwards.
///
/// @param dialog dialog that closes or joins
/// @param event click; the hit control is the reference at +4
/// @param hooks calls this routine does not make itself
void enter_game_password_handle_password(
    PasswordDialog& dialog, const messages::ControlClick& event, const PasswordHooks& hooks
);

/// Builds the internet-play dialog and returns it.
///
/// @param screen screen that is filled
/// @param from_service 1 when a service game is waiting
/// @param creator nonzero when this seat created the game
/// @param game_name game name applied for a service game
/// @param blank name applied otherwise
/// @param directplay_warn nonzero forces the direct-play notice
/// @param hooks calls this routine does not make itself
/// @return `screen`
SelectGame* ui_fill_boneyards_play_dialog(
    SelectGame& screen,
    int32_t from_service,
    int32_t creator,
    const char* game_name,
    const char* blank,
    uint8_t directplay_warn,
    const PlayDialogHooks& hooks
);

/// Releases the select-game screen.
///
/// @param screen screen that is released
/// @param hooks calls this routine does not make itself
void select_game_destroy(SelectGame& screen, const ScreenHooks& hooks);

/// Opens the select-game follow-up when `which` is 4.
///
/// @param which page selector; 4 opens the follow-up
/// @param hooks calls this routine does not make itself
void ui_open_select_game(int32_t which, const ScreenHooks& hooks);

/// Handles Ok and Cancel on the host form.
///
/// @param form form that is closed or advanced
/// @param event click; the hit control is the reference at +4
/// @param hooks calls this routine does not make itself
void host_game_handle_host_form(
    HostForm& form, const messages::ControlClick& event, const HostFormHooks& hooks
);

/// Reads the three host lines, registers the player, and opens the room.
///
/// @param form form that supplies the lines and then closes
/// @param hooks calls this routine does not make itself
void ui_open_battle_menu(HostForm& form, const HostFormHooks& hooks);

/// Opens the game list after leaving the battle room or a completed game.
/// @param hooks game list storage and session settings
void open_game_list(const BattleLeaveHooks& hooks);

/// Destroys the battle-menu panel and opens the next screen.
///
/// Mode 2 notifies the session. Any other mode builds the play dialog.
/// `unused` is not read.
///
/// @param session session mode, title and list
/// @param unused value that is not read
/// @param hooks calls this routine does not make itself
void ui_destroy_battle_menu(
    FrontendSession& session, int32_t unused, const BattleLeaveHooks& hooks
);

/// Releases the battle menu, its lists and its lines.
///
/// @param screen menu that is released
/// @param session session list used when the menu is still live
/// @param menu_mark mark cleared before the releases
/// @param hooks calls this routine does not make itself
void battle_menu_destroy(
    BattleMenuScreen& screen,
    FrontendSession& session,
    uint8_t& menu_mark,
    const BattleDestroyHooks& hooks
);

/// Releases the map menu, its names and its lists.
///
/// @param menu menu that is released
/// @param hooks calls this routine does not make itself
void choose_map_menu_destroy(profiles::MapChooser& menu, const ScreenHooks& hooks);

/// Handles OK, Cancel and the map list.
///
/// @param menu menu whose close byte may be set
/// @param event click; kind 2 on the list takes the map
/// @param hooks calls this routine does not make itself
void choose_map_menu_handle_map_choice(
    profiles::MapChooser& menu, const messages::ControlClick& event, const MapChoiceHooks& hooks
);

/// Returns the highest unit limit a room lets a match have.
///
/// @param unit_ceiling the unit limit in Settings, or zero for the original game's room
/// @return the limit at the slider's far end
[[nodiscard]] constexpr int32_t room_unit_ceiling(int32_t unit_ceiling) noexcept {
    if (unit_ceiling <= 0)
        return OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX;
    if (unit_ceiling < OA_KINGDOMS_UNIT_MODULUS_MIN)
        return OA_KINGDOMS_UNIT_MODULUS_MIN;
    return unit_ceiling < OA_KINGDOMS_UNIT_MODULUS_MAX ? unit_ceiling
                                                       : OA_KINGDOMS_UNIT_MODULUS_MAX;
}

/// Holds a unit limit to what a room offers.
///
/// @param units the limit asked for
/// @param unit_ceiling the unit limit in Settings, or zero for the original game's room
/// @return the limit the room keeps
[[nodiscard]] constexpr int32_t room_units(int32_t units, int32_t unit_ceiling) noexcept {
    const int32_t highest = room_unit_ceiling(unit_ceiling);
    if (units < OA_KINGDOMS_UNIT_MODULUS_MIN)
        return OA_KINGDOMS_UNIT_MODULUS_MIN;
    return units < highest ? units : highest;
}

/// Paints the match-option pictures, the unit slider and its caption.
///
/// Returns at once when the row is not live, `force` is 0, and `locked` is 0.
///
/// @param row picture row
/// @param ignored value that is not read
/// @param force nonzero paints even when the row is not live and nothing is locked
/// @param settings match settings the pictures read
/// @param info seat info whose host flag selects one picture
/// @param mission_mark mission value forwarded to the cheat picture
/// @param locked nonzero paints even when the row is not live
/// @param hooks calls this routine does not make itself
void ui_apply_match_option_widgets(
    MatchOptionRow& row,
    int32_t ignored,
    uint8_t force,
    const oa::kingdoms::KingdomsMatchSettings& settings,
    const oa::kingdoms::KingdomsPlayerInfo& info,
    const int32_t* mission_mark,
    int32_t locked,
    const MatchOptionHooks& hooks
);

/// Forwards a main-menu key and returns the handler's low byte.
///
/// The key code is the word at +4 of the click record.
///
/// @param menu menu forwarded with the key
/// @param event key notification
/// @param hooks enter and escape call
/// @return low byte of the handler result
uint8_t
main_menu_on_key(MenuScreen& menu, const messages::ControlClick& event, const KeyHooks& hooks);

/// Releases the player screen.
///
/// @param screen screen that is released
/// @param hooks calls this routine does not make itself
void select_player_destroy(PlayerScreen& screen, const ScreenHooks& hooks);

/// Releases the player-and-campaign screen.
///
/// @param screen screen that is released
/// @param hooks calls this routine does not make itself
void select_player_and_campaign_destroy(PlayerScreen& screen, const ScreenHooks& hooks);

/// Enables the OK button when the edit line or the player list has something.
///
/// An empty line and an empty list disable the button.
///
/// @param screen screen the widgets are found on
/// @param hooks calls this routine does not make itself
void select_player_and_campaign_edit_player(PlayerScreen& screen, const PlayerEditHooks& hooks);

/// Releases the book screen's two lines and its panel.
///
/// @param screen screen that is released
/// @param hooks calls this routine does not make itself
void bod_main_destroy(BookScreen& screen, const ScreenHooks& hooks);

/// Applies a pending profile, then sets the previous and next page buttons.
///
/// The open book is the account's current node, and the mission is that
/// book's current page. Both nodes are resolved through the store.
///
/// @param screen book screen
/// @param account profile that selects the book
/// @param profile_name saved profile name
/// @param profile_ready 0 returns 0 before the buttons move
/// @param blank text used when a favorite is absent
/// @param hooks calls this routine does not make itself
/// @return 0, or the picture call's result when next-page is turned off
int32_t bod_main_refresh_page(
    BookScreen& screen,
    const profiles::PageCursor& account,
    const char* profile_name,
    int32_t profile_ready,
    const char* blank,
    const PageHooks& hooks
);

/// Handles a book key. Returns 1.
///
/// A handled enter or escape returns 1 without changing the line. The first
/// key primes the line as `xxxxxx`. Later keys append. The line `wasabi`
/// stores the book's mission count at the mission total.
///
/// @param screen book screen forwarded with the key
/// @param event key notification; the code is the word at +4
/// @param line line that accumulates keys
/// @param account profile that selects the book; the selected book's
/// mission total is written
/// @param hooks calls this routine does not make itself
/// @return 1
uint8_t bod_main_on_key(
    BookScreen& screen,
    const messages::ControlClick& event,
    CheatLine& line,
    const profiles::PageCursor& account,
    const KeyHooks& hooks
);

} // namespace oa::kingdoms::ui::frontend
