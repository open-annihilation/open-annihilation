// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The movie player, the blank screen object and its child, a button line on
// a menu, and the gathering-list menus.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend::objects {

/// Names the routines in this group that have no body yet.
///
/// @return an empty list once every routine here has a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Calls that give the movie player its sound. An unset call ends the program
/// and names the call.
///
/// `miles_opener` is the movie library's own opener. It is an address, and
/// this routine does not call it. `set_sound` receives that address and then
/// the driver. One call is the whole sound step.
struct MoviePlayerHooks {
    void* context = nullptr;
    uintptr_t miles_opener = 0;
    void (*set_sound)(void* context, uintptr_t opener, uint32_t driver) = nullptr;
};

/// Clears the player and selects its sound system.
///
/// The picture, the frame, the surface, the lock and the spare word are
/// clear, and the result is the not-started value. The lock argument is left
/// as the caller filled it. `audio_driver` is the word at byte 0x2a8 of the
/// object the match's mission slot points at. That object does not name the
/// word yet, so this routine takes the word from its caller.
///
/// @param player storage the caller owns
/// @param audio_driver driver word from the mission object
/// @param hooks sound call; an unset call ends the program
/// @return the same player
[[nodiscard]] oa::kingdoms::KingdomsMoviePlayer* ui_init_movie_player(
    oa::kingdoms::KingdomsMoviePlayer& player, uint32_t audio_driver, const MoviePlayerHooks& hooks
);

/// Storage the blocks of this group live in. The owner issues each
/// reference and resolves it; 0 is never a block.
///
/// A reference is a byte address in the owner's space: a block's reference
/// plus an offset inside the block names that byte. The menu's vectors keep
/// their end and capacity that way, as the block's reference plus the bytes
/// used and the bytes held. Only a block's own reference is resolved.
/// An unset call ends the program and names the call.
struct ObjectStore {
    void* context = nullptr;
    /// Returns a new block of the given size, or 0 when none is left.
    oa_ref32 (*allocate)(void* context, uint32_t bytes) = nullptr;
    /// Returns the bytes of a live block.
    uint8_t* (*bytes)(void* context, oa_ref32 reference) = nullptr;
};

/// Child of the blank screen object. The first word is cleared, and the
/// remaining bytes are cleared with it. Nothing reads those bytes. The
/// block is 0x109 bytes.
#pragma pack(push, 1)

struct BlankChild {
    uint32_t head{};
    uint8_t rest[0x105]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BlankChild, 0x109);
OA_ASSERT_OFFSET(BlankChild, head, 0x00);

/// Node of the blank object's list. An empty list's node links to itself
/// both ways. `value` is not written.
#pragma pack(push, 1)

struct BlankListNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    uint32_t value{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BlankListNode, 0x0c);
OA_ASSERT_OFFSET(BlankListNode, next, 0x00);
OA_ASSERT_OFFSET(BlankListNode, previous, 0x04);
OA_ASSERT_OFFSET(BlankListNode, value, 0x08);

/// The blank object's list: a leading byte, the node and the number of
/// entries. The leading byte is stored as 0: it is not read. The three bytes
/// after it are not written.
#pragma pack(push, 1)

struct BlankList {
    uint8_t lead{};
    uint8_t pad[3]{};
    oa_ref32 node{};
    int32_t count{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BlankList, 0x0c);
OA_ASSERT_OFFSET(BlankList, lead, 0x00);
OA_ASSERT_OFFSET(BlankList, node, 0x04);
OA_ASSERT_OFFSET(BlankList, count, 0x08);

/// Blank screen object. The words the opener clears are named here. Carried
/// bytes are not written. Each leading byte of a pointer vector is stored as
/// 0: the byte is not read. `list` is the list's block, 0 when it is missing.
/// `child` is the child's block, 0 when it is missing. `choice` is the unset
/// choice.
#pragma pack(push, 1)

struct BlankObject {
    uint32_t cleared[7]{};
    oa_ref32 list{};
    uint8_t after_list[0x0c]{};
    uint8_t before_vector{};
    uint8_t vector_lead{};
    uint8_t vector_pad[3]{};
    oa_ref32 vector_begin{};
    oa_ref32 vector_end{};
    oa_ref32 vector_capacity{};
    uint8_t before_choice{};
    int32_t choice{};
    uint8_t after_choice{};
    uint8_t before_child[0x25]{};
    oa_ref32 child{};
    uint8_t after_child{};
    uint32_t cleared_after_child{};
    uint32_t cleared_after_child_next{};
    uint8_t after_cleared_pair{};
    uint8_t mid_gap[0x0f]{};
    uint8_t mid_cleared{};
    uint8_t after_mid[0x0f]{};
    uint32_t before_tail{};
    uint8_t tail_lead{};
    uint8_t tail_pad[3]{};
    oa_ref32 tail_begin{};
    oa_ref32 tail_end{};
    oa_ref32 tail_capacity{};
    uint8_t tail_carried[0x08]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BlankObject, 0xb1);
OA_ASSERT_OFFSET(BlankObject, cleared, 0x00);
OA_ASSERT_OFFSET(BlankObject, list, 0x1c);
OA_ASSERT_OFFSET(BlankObject, before_vector, 0x2c);
OA_ASSERT_OFFSET(BlankObject, vector_lead, 0x2d);
OA_ASSERT_OFFSET(BlankObject, vector_begin, 0x31);
OA_ASSERT_OFFSET(BlankObject, vector_end, 0x35);
OA_ASSERT_OFFSET(BlankObject, vector_capacity, 0x39);
OA_ASSERT_OFFSET(BlankObject, before_choice, 0x3d);
OA_ASSERT_OFFSET(BlankObject, choice, 0x3e);
OA_ASSERT_OFFSET(BlankObject, after_choice, 0x42);
OA_ASSERT_OFFSET(BlankObject, child, 0x68);
OA_ASSERT_OFFSET(BlankObject, after_child, 0x6c);
OA_ASSERT_OFFSET(BlankObject, cleared_after_child, 0x6d);
OA_ASSERT_OFFSET(BlankObject, cleared_after_child_next, 0x71);
OA_ASSERT_OFFSET(BlankObject, after_cleared_pair, 0x75);
OA_ASSERT_OFFSET(BlankObject, mid_cleared, 0x85);
OA_ASSERT_OFFSET(BlankObject, before_tail, 0x95);
OA_ASSERT_OFFSET(BlankObject, tail_lead, 0x99);
OA_ASSERT_OFFSET(BlankObject, tail_begin, 0x9d);
OA_ASSERT_OFFSET(BlankObject, tail_end, 0xa1);
OA_ASSERT_OFFSET(BlankObject, tail_capacity, 0xa5);

/// Allocates the child when `object.child` is still zero and stores its
/// block there. A missing block stores zero.
///
/// @param object blank screen object
/// @param store allocator of the child's block
void ui_alloc_child_once(BlankObject& object, const ObjectStore& store);

/// Clears the blank screen object, attaches an empty list, and allocates the
/// child when it is missing. A missing list stores zero and still allocates
/// the child. A list whose node cannot be allocated ends the program and
/// names the list.
///
/// @param object storage the caller owns
/// @param store allocator of the list, its node and the child
/// @return the same object
[[nodiscard]] BlankObject* ui_init_blank_object(BlankObject& object, const ObjectStore& store);

/// How many button children, and how many line commands, one menu keeps.
/// The binders add at most four lines. Each vector's block holds this many
/// 4-byte entries, and a full block ends the program and names the list.
constexpr int k_line_limit = 4;

/// Right-click menu. The window is the placement's width and height. The
/// button vector starts at byte 0xa1 and the command vector at byte 0xb1.
/// Each starts with a leading byte, stored as 0: the byte is not read.
/// `button_begin` is the block of button children and `command_begin` the
/// block of line commands, each 0 until the first entry. Each end is the
/// block plus four bytes per entry, and each capacity the block plus four
/// bytes per entry it holds. `close_command` closes the menu. `line_count`
/// is 1 for the button line and 2, 3 or 4 for the binders. `after_count` is
/// carried.
#pragma pack(push, 1)

struct RightClickMenu {
    oa::kingdoms::KingdomsWindow window{};
    uint8_t before_buttons[0xa1 - 0x79]{};
    uint8_t button_lead{};
    uint8_t button_pad[3]{};
    oa_ref32 button_begin{};
    oa_ref32 button_end{};
    oa_ref32 button_capacity{};
    uint8_t command_lead{};
    uint8_t command_pad[3]{};
    oa_ref32 command_begin{};
    oa_ref32 command_end{};
    oa_ref32 command_capacity{};
    uint32_t close_command{};
    uint32_t line_count{};
    uint32_t after_count{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(RightClickMenu, 0xcd);
OA_ASSERT_OFFSET(RightClickMenu, window, 0x00);
OA_ASSERT_OFFSET(RightClickMenu, button_lead, 0xa1);
OA_ASSERT_OFFSET(RightClickMenu, button_begin, 0xa5);
OA_ASSERT_OFFSET(RightClickMenu, button_end, 0xa9);
OA_ASSERT_OFFSET(RightClickMenu, button_capacity, 0xad);
OA_ASSERT_OFFSET(RightClickMenu, command_lead, 0xb1);
OA_ASSERT_OFFSET(RightClickMenu, command_begin, 0xb5);
OA_ASSERT_OFFSET(RightClickMenu, command_end, 0xb9);
OA_ASSERT_OFFSET(RightClickMenu, command_capacity, 0xbd);
OA_ASSERT_OFFSET(RightClickMenu, close_command, 0xc1);
OA_ASSERT_OFFSET(RightClickMenu, line_count, 0xc5);
OA_ASSERT_OFFSET(RightClickMenu, after_count, 0xc9);

/// Bytes asked of the store for one menu. This is the menu record's size.
constexpr int k_menu_bytes = static_cast<int>(sizeof(RightClickMenu));

/// Calls that arm one button line. An unset call ends the program and names
/// the call.
///
/// `find_button` returns the child of that name. The text is the decimal of
/// 1, written by this routine. `set_pair` receives the child, which pair, and
/// the value. `set_colour` receives the child and four channels, red then
/// green then blue then alpha. `label_child` receives the child, the label
/// text, and 0. Both pairs, the colour and the label go to the menu's first
/// child.
struct ButtonMenuHooks {
    void* context = nullptr;
    oa_ref32 (*find_button)(void* context, oa_ref32 menu, char* text, const char* name) = nullptr;
    void (*set_pair)(void* context, oa_ref32 child, int which, int value) = nullptr;
    void (*set_colour)(void* context, oa_ref32 child, int red, int green, int blue, int alpha) =
        nullptr;
    void (*label_child)(void* context, oa_ref32 child, const char* label, int trailing) = nullptr;
};

/// Sets the line count to 1, finds the child named Button, and appends the
/// child and the handler. `close_command` is kept on the menu. Both pairs,
/// the colour and the label go to the first child.
///
/// When the menu allocation has failed, the caller does not make this call:
/// the call needs the menu, and a null menu would fault here. The file load
/// still runs, and the menu is not placed.
///
/// @param menu menu that receives the line, a block of `store`
/// @param label text passed on to the first child
/// @param handler command appended to the command vector
/// @param close_command command kept after the vectors
/// @param store owner of the menu and of the vectors' blocks
/// @param hooks button calls; an unset call ends the program
/// @quirk When the menu already has a child, the pairs, the colour and the
/// label are applied to that first child, not to the child this call appended.
void ui_push_button_child(
    oa_ref32 menu,
    const char* label,
    uint32_t handler,
    uint32_t close_command,
    const ObjectStore& store,
    const ButtonMenuHooks& hooks
);

/// Which list a row belongs to. Kinds other than the one the menu asked for
/// count as a failed lookup.
enum class ListRowKind : uint8_t { other = 0, people = 1, chat = 2, battle = 3 };

/// One person on a gathering list.
#pragma pack(push, 1)

struct PeopleRow {
    uint8_t head[0x186]{};
    uint32_t invite = 0;
    uint8_t muted = 0;
    uint8_t whisper_locked = 0;
    uint32_t flags = 0;
    uint8_t mid[0x76]{};
    uint32_t status = 0;
};

#pragma pack(pop)

OA_ASSERT_OFFSET(PeopleRow, invite, 0x186);
OA_ASSERT_OFFSET(PeopleRow, muted, 0x18a);
OA_ASSERT_OFFSET(PeopleRow, whisper_locked, 0x18b);
OA_ASSERT_OFFSET(PeopleRow, flags, 0x18c);
OA_ASSERT_OFFSET(PeopleRow, status, 0x206);

/// One battle on a gathering list.
#pragma pack(push, 1)

struct BattleRow {
    uint8_t head[0xac]{};
    uint32_t code = 0;
    uint8_t mid[0x129]{};
    uint32_t joinable = 0;
};

#pragma pack(pop)

OA_ASSERT_OFFSET(BattleRow, code, 0xac);
OA_ASSERT_OFFSET(BattleRow, joinable, 0x1d9);

/// Widget that shows one gathering list. `people_slot` is the battle and
/// people row. `chat_slot` is the chat row. Each holds the row's reference,
/// 0 when empty. The bytes between the slots are carried.
#pragma pack(push, 1)

struct ListWidget {
    uint8_t carried[0xa0]{};
    oa_ref32 people_slot{};
    uint8_t between[0xb4 - 0xa4]{};
    oa_ref32 chat_slot{};
};

#pragma pack(pop)

OA_ASSERT_OFFSET(ListWidget, people_slot, 0xa0);
OA_ASSERT_OFFSET(ListWidget, chat_slot, 0xb4);

/// Screen that owns the gathering lists.
///
/// The screen is a window, closed through `window.close`. The four
/// list-widget words at bytes 0xd6, 0xda, 0xde and 0xe2 hold the widgets'
/// references. `ready` is set once a join's keys are applied. The house id is
/// at byte 0x1af and the house byte at 0x1b3. `join_mark` is cleared when a
/// join's keys are read. The three row words at bytes 0x1f4, 0x1f8 and 0x1fc
/// hold the kept rows' references, 0 when none is kept.
#pragma pack(push, 1)

struct GatheringScreen {
    oa::kingdoms::KingdomsWindow window{};
    uint8_t carried_to_widgets[0xd6 - 0x79]{};
    oa_ref32 chat_widget{};
    oa_ref32 people_widget{};
    oa_ref32 battle_widget{};
    oa_ref32 typed_widget{};
    uint8_t carried_to_ready[0x1a5 - 0xe6]{};
    uint8_t ready{};
    uint8_t carried_to_house[0x1af - 0x1a6]{};
    uint32_t house_id{};
    uint8_t house_flag{};
    uint8_t carried_to_mark[0x1d5 - 0x1b4]{};
    uint8_t join_mark{};
    uint8_t carried_to_rows[0x1f4 - 0x1d6]{};
    oa_ref32 chat_row{};
    oa_ref32 people_row{};
    oa_ref32 battle_row{};
};

#pragma pack(pop)

OA_ASSERT_OFFSET(GatheringScreen, window.close, 0x17);
OA_ASSERT_OFFSET(GatheringScreen, chat_widget, 0xd6);
OA_ASSERT_OFFSET(GatheringScreen, people_widget, 0xda);
OA_ASSERT_OFFSET(GatheringScreen, battle_widget, 0xde);
OA_ASSERT_OFFSET(GatheringScreen, typed_widget, 0xe2);
OA_ASSERT_OFFSET(GatheringScreen, ready, 0x1a5);
OA_ASSERT_OFFSET(GatheringScreen, house_id, 0x1af);
OA_ASSERT_OFFSET(GatheringScreen, house_flag, 0x1b3);
OA_ASSERT_OFFSET(GatheringScreen, join_mark, 0x1d5);
OA_ASSERT_OFFSET(GatheringScreen, chat_row, 0x1f4);
OA_ASSERT_OFFSET(GatheringScreen, people_row, 0x1f8);
OA_ASSERT_OFFSET(GatheringScreen, battle_row, 0x1fc);

/// House ids at or above this value do not offer an invite.
constexpr uint32_t k_house_limit = 0x10000000u;

/// Width and height of the desktop. They are the first two words of the match
/// record's trailing block. That block is not split yet, so this routine
/// takes the two words from its caller.
struct DeskSize {
    int width = 0;
    int height = 0;
};

/// The row a gathering menu is opened for. `reference` is the row's
/// reference, 0 when the lookup failed. `record` is the row's bytes, read as
/// a person or a battle by the list kind. `kind` is the type used for list
/// kinds 1, 2 and 3.
struct GatheringRow {
    oa_ref32 reference = 0;
    void* record = nullptr;
    ListRowKind kind = ListRowKind::other;
};

/// Calls that build one gathering menu. An unset call ends the program and
/// names the call.
///
/// The menu is a block of the store, allocated in the routine; a menu
/// reference of 0 is a failed allocation. `construct_menu` prepares that
/// block and belongs to another module, so it stays a call the owner binds.
/// `load_menu` reads the named file into the menu, including its width and
/// height, and is still called when the menu is 0. Each binder receives the
/// menu, then each line's text and the command that line runs, then the
/// command that closes the menu. The one-, two-, three- and four-line binders
/// are one routine over the line count. None of those three binders is
/// declared in this module yet. `place_menu` puts the menu at the adjusted
/// origin and is skipped when the menu is 0. `row_matches` answers whether
/// the row is the named type; only the low byte of the result is read.
/// `widget` resolves a widget word of the screen to the widget it names.
/// The command words are the commands each line runs.
///
/// When allocation fails, a one-line menu is not armed: that call needs the
/// menu and would fault. The file is still loaded and the menu is not placed.
/// Two-, three- and four-line menus are still bound with a menu of 0.
struct GatheringHooks {
    void* context = nullptr;
    void (*construct_menu)(void* context, oa_ref32 menu) = nullptr;
    void (*load_menu)(void* context, oa_ref32 menu, const char* file) = nullptr;
    void (*bind_two)(
        void* context,
        oa_ref32 menu,
        const char* first,
        uint32_t first_action,
        const char* second,
        uint32_t second_action,
        uint32_t close_action
    ) = nullptr;
    void (*bind_three)(
        void* context,
        oa_ref32 menu,
        const char* first,
        uint32_t first_action,
        const char* second,
        uint32_t second_action,
        const char* third,
        uint32_t third_action,
        uint32_t close_action
    ) = nullptr;
    void (*bind_four)(
        void* context,
        oa_ref32 menu,
        const char* first,
        uint32_t first_action,
        const char* second,
        uint32_t second_action,
        const char* third,
        uint32_t third_action,
        const char* fourth,
        uint32_t fourth_action,
        uint32_t close_action
    ) = nullptr;
    void (*place_menu)(void* context, oa_ref32 menu, int x, int y) = nullptr;
    int (*row_matches)(void* context, oa_ref32 row, const char* type_name) = nullptr;
    ListWidget& (*widget)(void* context, oa_ref32 reference) = nullptr;
    ButtonMenuHooks buttons{};
    uint32_t view_profile = 0;
    uint32_t toggle_whisper = 0;
    uint32_t toggle_mute = 0;
    uint32_t invite_house = 0;
    uint32_t view_gathering = 0;
    uint32_t enter_gathering = 0;
    uint32_t hide_gathering = 0;
    uint32_t go_to = 0;
    uint32_t page_person = 0;
    uint32_t find_battle = 0;
    uint32_t view_battle = 0;
    uint32_t join_battle = 0;
    uint32_t close_menu = 0;
    uint32_t darien = 0;
    uint32_t go_to_server = 0;
};

/// Opens the menu for one gathering-list row.
///
/// Kind 0 and kinds above 4 do nothing. Kind 1 is a person, kind 2 a chat
/// room, kind 3 a battle, and kind 4 asks the row which of those it is.
/// The row's reference is kept in the screen and in the list's widget.
/// The menu is moved so it stays on the desktop. A sum that meets the
/// desktop edge is moved, on both axes.
///
/// @param screen gathering screen
/// @param origin_x requested left edge
/// @param origin_y requested top edge
/// @param kind which list the row came from
/// @param row the row's reference, its bytes and its type
/// @param desk desktop width and height
/// @param store owner of the menu and of its vectors' blocks
/// @param hooks menu calls; an unset call ends the program
/// @quirk `row_matches` is read as a byte. A result whose low byte is 0
/// counts as no match even when the rest of the word is not 0.
void ui_fill_boneyards_lists(
    GatheringScreen& screen,
    int origin_x,
    int origin_y,
    int kind,
    const GatheringRow& row,
    DeskSize desk,
    const ObjectStore& store,
    const GatheringHooks& hooks
);

} // namespace oa::kingdoms::ui::frontend::objects
