// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Screen files, help text, key bindings, leaving a battle, and the interface
// and sound options.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend::screens {

/// Names of this group that have no body yet.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Characters copied out of a help line before the scan.
inline constexpr int k_help_chars = 127;

#pragma pack(push, 1)

/// Bytes of a screen file and the stream opened over them.
struct ScreenFile {
    oa_ref32 bytes{};
    oa_ref32 stream{};
};

OA_ASSERT_SIZE(ScreenFile, 8);
OA_ASSERT_OFFSET(ScreenFile, bytes, 0);
OA_ASSERT_OFFSET(ScreenFile, stream, 4);

/// A panel and the two help lines stored after it.
struct HelpPrefix {
    KingdomsWindow window{};
    KingdomsStringObject enter{};
    KingdomsStringObject escape{};
};

OA_ASSERT_SIZE(HelpPrefix, 0x99);
OA_ASSERT_OFFSET(HelpPrefix, window, 0);
OA_ASSERT_OFFSET(HelpPrefix, enter, 0x79);
OA_ASSERT_OFFSET(HelpPrefix, escape, 0x89);

/// A dialog. The two bytes after the help lines choose the counters and
/// whether opening places the dialog. The brush follows them.
struct HelpDialog {
    HelpPrefix help{};
    uint8_t count_when_open{};
    uint8_t place_when_open{};
    oa_ref32 brush{};
    uint8_t kept{};
    uint8_t dismiss_on_close{};
};

OA_ASSERT_SIZE(HelpDialog, 0xa1);
OA_ASSERT_OFFSET(HelpDialog, count_when_open, 0x99);
OA_ASSERT_OFFSET(HelpDialog, place_when_open, 0x9a);
OA_ASSERT_OFFSET(HelpDialog, brush, 0x9b);
OA_ASSERT_OFFSET(HelpDialog, kept, 0x9f);
OA_ASSERT_OFFSET(HelpDialog, dismiss_on_close, 0xa0);

/// Confirm or surrender dialog. The choice reference, the cursor mark, the
/// desktop query and the cursor hold follow the dialog.
struct ConfirmDialog {
    HelpDialog dialog{};
    uint8_t after_dialog{};
    uint8_t pad_after_dialog{};
    oa_ref32 on_choice{};
    oa_ref32 cursor_mark{};
    oa_ref32 desktop_query{};
    oa_ref32 cursor_hold{};
};

OA_ASSERT_SIZE(ConfirmDialog, 0xb3);
OA_ASSERT_OFFSET(ConfirmDialog, after_dialog, 0xa1);
OA_ASSERT_OFFSET(ConfirmDialog, on_choice, 0xa3);
OA_ASSERT_OFFSET(ConfirmDialog, cursor_mark, 0xa7);
OA_ASSERT_OFFSET(ConfirmDialog, desktop_query, 0xab);
OA_ASSERT_OFFSET(ConfirmDialog, cursor_hold, 0xaf);

/// Leave dialog. A help dialog plus the desktop object released before the exit.
struct LeaveDialog {
    HelpDialog dialog{};
    oa_ref32 held{};
};

OA_ASSERT_SIZE(LeaveDialog, 0xa5);
OA_ASSERT_OFFSET(LeaveDialog, held, 0xa1);

/// Interface page. The choices reference and the control references follow
/// the help lines.
struct InterfacePage {
    HelpPrefix help{};
    oa_ref32 options{};
    oa_ref32 game_speed{};
    oa_ref32 scroll_speed{};
    oa_ref32 text_delay{};
    oa_ref32 text_lines{};
    oa_ref32 game_speed_value{};
    oa_ref32 scroll_speed_value{};
    oa_ref32 text_delay_value{};
    oa_ref32 text_lines_value{};
    oa_ref32 show_chat{};
    oa_ref32 interface_box{};
};

OA_ASSERT_SIZE(InterfacePage, 0xc5);
OA_ASSERT_OFFSET(InterfacePage, options, 0x99);
OA_ASSERT_OFFSET(InterfacePage, game_speed, 0x9d);
OA_ASSERT_OFFSET(InterfacePage, scroll_speed, 0xa1);
OA_ASSERT_OFFSET(InterfacePage, text_delay, 0xa5);
OA_ASSERT_OFFSET(InterfacePage, text_lines, 0xa9);
OA_ASSERT_OFFSET(InterfacePage, game_speed_value, 0xad);
OA_ASSERT_OFFSET(InterfacePage, scroll_speed_value, 0xb1);
OA_ASSERT_OFFSET(InterfacePage, text_delay_value, 0xb5);
OA_ASSERT_OFFSET(InterfacePage, text_lines_value, 0xb9);
OA_ASSERT_OFFSET(InterfacePage, show_chat, 0xbd);
OA_ASSERT_OFFSET(InterfacePage, interface_box, 0xc1);

/// Sound page. The two magnitudes are 64 and 100.
struct SoundPage {
    HelpPrefix help{};
    oa_ref32 options{};
    oa_ref32 sound_on{};
    oa_ref32 unit_sounds{};
    oa_ref32 volume{};
    oa_ref32 volume_value{};
    float loudness{};
    float loudness_span{};
};

OA_ASSERT_SIZE(SoundPage, 0xb5);
OA_ASSERT_OFFSET(SoundPage, options, 0x99);
OA_ASSERT_OFFSET(SoundPage, sound_on, 0x9d);
OA_ASSERT_OFFSET(SoundPage, unit_sounds, 0xa1);
OA_ASSERT_OFFSET(SoundPage, volume, 0xa5);
OA_ASSERT_OFFSET(SoundPage, volume_value, 0xa9);
OA_ASSERT_OFFSET(SoundPage, loudness, 0xad);
OA_ASSERT_OFFSET(SoundPage, loudness_span, 0xb1);

/// Key page. The stream object begins after the help lines. `stream_status`
/// is the byte tested with mask 6 before a row is prepared. The stream's
/// address is the page, so that test does not take the empty arm.
struct KeyBindingsPage {
    HelpPrefix help{};
    uint8_t stream_status{};
};

OA_ASSERT_SIZE(KeyBindingsPage, 0x9a);
OA_ASSERT_OFFSET(KeyBindingsPage, stream_status, 0x99);

/// Choices the interface page reads. Unread bytes stay carried.
struct InterfaceChoices {
    uint8_t carried[4]{};
    uint8_t show_chat{};
    uint8_t use_left_click{};
    uint8_t carried_tail[2]{};
    int32_t text_delay{};
    int32_t text_lines{};
    int32_t scroll_speed{};
    int32_t game_speed{};
};

OA_ASSERT_SIZE(InterfaceChoices, 0x18);
OA_ASSERT_OFFSET(InterfaceChoices, show_chat, 4);
OA_ASSERT_OFFSET(InterfaceChoices, use_left_click, 5);
OA_ASSERT_OFFSET(InterfaceChoices, text_delay, 8);
OA_ASSERT_OFFSET(InterfaceChoices, text_lines, 0xc);
OA_ASSERT_OFFSET(InterfaceChoices, scroll_speed, 0x10);
OA_ASSERT_OFFSET(InterfaceChoices, game_speed, 0x14);

/// Sound block stored on the sound page. This page does not read its bytes.
struct SoundChoices {
    uint8_t carried[4]{};
};

OA_ASSERT_SIZE(SoundChoices, 4);

/// Session fields this screen reads. The session owner keeps the rest.
struct SessionView {
    uint8_t before_side[0x2c]{};
    uint8_t side{};
    uint8_t after_side[0x10]{};
    uint8_t active{};
    uint8_t after_active[5]{};
    uint8_t identity[37]{};
    uint8_t after_identity[5]{};
    int32_t kind{};
    uint8_t after_kind[0x3c]{};
    uint32_t token{};
};

OA_ASSERT_SIZE(SessionView, 0xb1);
OA_ASSERT_OFFSET(SessionView, side, 0x2c);
OA_ASSERT_OFFSET(SessionView, active, 0x3d);
OA_ASSERT_OFFSET(SessionView, identity, 0x43);
OA_ASSERT_OFFSET(SessionView, kind, 0x6d);
OA_ASSERT_OFFSET(SessionView, token, 0xad);

/// Window stack consulted when a dialog closes. Equal ends mean it is empty.
struct WindowStack {
    uint8_t carried[0x20]{};
    oa_ref32 begin{};
    oa_ref32 end{};
};

OA_ASSERT_SIZE(WindowStack, 0x28);
OA_ASSERT_OFFSET(WindowStack, begin, 0x20);
OA_ASSERT_OFFSET(WindowStack, end, 0x24);

/// Key notification. This is not a control click: the second word is the key
/// code, not the control that was hit.
struct KeyPress {
    uint32_t carried{};
    int32_t key{};
};

OA_ASSERT_SIZE(KeyPress, 8);
OA_ASSERT_OFFSET(KeyPress, key, 4);

#pragma pack(pop)

/// Counters and text this screen owns beside the match record.
///
/// `lobby_battle` stands in for the match byte that chooses the surrender
/// wording. That byte still sits in an unnamed block of the match record.
/// `service` is the online session's reference, zero when there is none.
/// `lobbied` is compared with 1. `service_flags` bit 0 chooses the shields,
/// and bit 1 is the shield argument. Help lines and key phrases are string
/// objects the string owner reserves and releases. This screen does not keep
/// a store of them.
struct ScreenMenuState {
    int32_t open_dialogs = 0;
    int32_t counted_dialogs = 0;
    int32_t help_statics = 0;
    uint8_t surrender_open = 0;
    int32_t surrender_choice = 0;
    int32_t lobbied = 0;
    uint32_t service_flags = 0;
    uint8_t lobby_battle = 0;
    char help_scratch[128]{};
    oa_ref32 service = 0;
};

/// Calls these screens do not make themselves.
///
/// An unset call ends the program and names the call. The owner of each
/// call binds it. File length and reading are the file layer. Storage that
/// reaches the operating system is the runtime allocator. Streams, panels,
/// dialogs, groups, statics, lists, sliders, focus, brushes and cursors are
/// the screen runtime. Centring a window and holding a cursor are the profile
/// group. Preparing a load is the runtime module and is still unnamed. The
/// text lock is the text module. Help lines and key phrases are reserved
/// through the string owner. Key rows are the platform. The identity post is
/// the platform and has no row in this module's table. The caption lookup,
/// the online launch, the logout and the update console are the network
/// session. Shields and the war console are the campaign screens. Restoring
/// the menu display, the desktop query and the dismiss are the heads-up
/// display. The skirmish choice is the network transport. Each method table
/// is the reference the caller supplies.
///
/// A null result means the object was not created, except where a comment
/// says the result is a caption. `find_child` returns null when the child is
/// absent, and a null class matches any class. `parent_enabled` and
/// `widget_named` return the low byte. `help_caption` may return null.
struct ScreenHooks {
    void* context{};
    /// Length of the screen file. Zero means the file is missing.
    uint32_t (*file_size)(void*, const char* path){};
    /// Storage of `size` bytes, or zero when none was given.
    oa_ref32 (*take_bytes)(void*, uint32_t size){};
    /// Bytes for a storage reference.
    char* (*bytes_of)(void*, oa_ref32 block){};
    /// Reads the file into the storage at `offset` for `size` bytes.
    void (*read_file)(void*, const char* path, oa_ref32 bytes, uint32_t offset, uint32_t size){};
    /// Stream object of the given size, or zero.
    oa_ref32 (*make_stream)(void*, uint32_t bytes){};
    /// Opens the stream over the bytes. The mode is 3 and the tail flag is 0.
    void (*open_stream)(
        void*, oa_ref32 stream, oa_ref32 bytes, uint32_t size, int32_t mode, int32_t flag
    ){};
    /// Finishes a stream. The reference may be zero.
    void (*finish_stream)(void*, oa_ref32 stream){};
    /// Destroys a live stream. The flag is 1.
    void (*destroy_stream)(void*, oa_ref32 stream, int32_t flag){};
    /// Releases storage.
    void (*release_bytes)(void*, oa_ref32 bytes){};
    /// Prepares a load. `scratch` is the caller's word.
    void (*prepare_load)(void*, oa_ref32 stream, int32_t* scratch){};
    /// Loads a panel from the stream.
    void (*load_panel)(void*, KingdomsWindow& panel, oa_ref32 stream){};
    /// Loads a dialog from the stream.
    void (*load_dialog)(void*, KingdomsWindow& dialog, oa_ref32 stream){};
    /// Loads a group from the stream.
    void (*load_group)(void*, KingdomsWindow& group, oa_ref32 stream){};
    /// Loads a static from the stream.
    void (*load_static)(void*, KingdomsWindow& control, oa_ref32 stream){};
    /// Builds a panel.
    void (*construct_panel)(void*, KingdomsWindow& panel){};
    /// Builds a dialog.
    void (*construct_dialog)(void*, KingdomsWindow& dialog){};
    /// Builds a group.
    void (*construct_group)(void*, KingdomsWindow& group){};
    /// Builds a static.
    void (*construct_static)(void*, KingdomsWindow& control){};
    /// First child of this name and class, or null.
    KingdomsWindow* (*find_child)(
        void*, KingdomsWindow* root, const char* name, const char* kind
    ){};
    /// Reference stored for a live control. Zero for null.
    oa_ref32 (*identify)(void*, const KingdomsWindow* control){};
    /// Control for a stored reference.
    KingdomsWindow& (*control)(void*, oa_ref32 ref){};
    /// Slider for a stored reference.
    KingdomsSlider& (*slider)(void*, oa_ref32 ref){};
    /// List for a stored reference.
    KingdomsListBox& (*list_box)(void*, oa_ref32 ref){};
    /// Makes the child current. Zero clears it.
    void (*set_active)(void*, KingdomsWindow& panel, oa_ref32 child){};
    /// Places the panel at the guide origin.
    void (*place)(void*, KingdomsWindow& panel, int32_t x, int32_t y){};
    /// Low byte: nonzero when a parent is showing the window.
    uint8_t (*parent_enabled)(void*, const KingdomsWindow& window){};
    /// Low byte: nonzero when the control has this name.
    uint8_t (*widget_named)(void*, oa_ref32 control, const char* name){};
    /// Forwards a key and returns the handler result.
    int32_t (*handle_command)(void*, KingdomsWindow& window, const KeyPress& press){};
    /// Clears the panel caption. The flag is 0.
    void (*clear_caption)(void*, KingdomsWindow& window, int32_t flag){};
    /// Help caption for the source, or null. `scratch` is the caller's word.
    const char* (*help_caption)(void*, oa_ref32 lock, oa_ref32 source, int32_t* scratch){};
    /// Releases a help caption returned by `help_caption`.
    void (*release_caption)(void*, const char* text){};
    /// Brush from four channels.
    oa_ref32 (*create_brush)(void*, int32_t red, int32_t green, int32_t blue, int32_t alpha){};
    /// Releases a brush.
    void (*release_brush)(void*, oa_ref32 brush){};
    /// Text lock.
    oa_ref32 (*text_lock)(void*){};
    /// Takes the text lock.
    void (*text_acquire)(void*, oa_ref32 lock){};
    /// Releases the text lock.
    void (*text_release)(void*, oa_ref32 lock){};
    /// Shows the cursor.
    void (*show_cursor)(void*){};
    /// Hides the cursor.
    void (*hide_cursor)(void*){};
    /// Applies a cursor hold. A stack hold passes 0. A stored hold passes the allocation.
    void (*apply_cursor)(void*, oa_ref32 hold){};
    /// Releases a desktop object before it is freed.
    void (*release_desktop)(void*, oa_ref32 desktop){};
    /// Frees a hold, a query or a caption block.
    void (*free_object)(void*, oa_ref32 object){};
    /// Delivers one click. The codes are 0x201 and then 0x202.
    void (*deliver_click)(void*, KingdomsWindow& control, uint32_t code, int32_t x, int32_t y){};
    /// New static of `bytes` bytes, or null. The help static asks for 0x79.
    KingdomsWindow* (*make_static)(void*, uint32_t bytes){};
    /// Destroys the node that was replaced.
    void (*destroy_node)(void*, KingdomsWindow& node){};
    /// Destroys the replaced control. The flag is 1.
    void (*destroy_control)(void*, KingdomsWindow& control, int32_t flag){};
    /// Names a control.
    void (*set_control_name)(void*, KingdomsWindow& control, const char* name){};
    /// Installs the key stream and returns the status byte.
    uint8_t (*install_key_stream)(void*, KeyBindingsPage& page){};
    /// Prepares one key row. Runs when the status mask is clear.
    void (*prepare_key_row)(void*, KeyBindingsPage& page){};
    /// Builds one key row and returns it.
    KingdomsWindow* (*make_key_row)(void*, KeyBindingsPage& page){};
    /// Stores the widget reference when the stream contains one. Otherwise leaves the slot clear.
    void (*build_widget)(void*, oa_ref32 stream, oa_ref32& widget){};
    /// Writes a caption and a flag.
    void (*set_caption)(void*, KingdomsWindow& control, const char* text, int32_t flags){};
    /// Writes a caption with no flag.
    void (*set_label)(void*, KingdomsWindow& control, const char* text){};
    /// Prepares a list.
    void (*prepare_list)(void*, KingdomsListBox& list){};
    /// Selects a list row.
    void (*select_list)(void*, KingdomsListBox& list, int32_t index){};
    /// Places a row on the list.
    void (*place_row)(void*, KingdomsListBox& list, KingdomsWindow& row){};
    /// How many key rows exist. The argument is 0.
    int32_t (*key_count)(void*, int32_t which){};
    /// Phrase for this row. Empty skips the row.
    const char* (*key_phrase)(void*, int32_t index){};
    /// Label for this row, or null on a continued line.
    const char* (*key_label)(void*, int32_t index){};
    /// Measures a phrase into the buffer, which is then split on newlines.
    void (*measure_phrase)(void*, oa_ref32 lock, int32_t width, char* phrase, int32_t style){};
    /// Display text for a key, or null when the key is absent.
    const char* (*lookup)(void*, const char* key){};
    /// Puts the template through the key stream. The template may be null.
    void (*write_template)(void*, KeyBindingsPage& page, KingdomsWindow* templ){};
    /// Slider maximum.
    void (*set_slider_max)(void*, KingdomsSlider& slider, int32_t maximum){};
    /// Slider position.
    void (*bind_slider)(void*, KingdomsSlider& slider, int32_t value){};
    /// Checkbox state.
    void (*set_check)(void*, KingdomsWindow& box, int32_t state){};
    /// Desktop query on `object`. The stored result is the return, not the object.
    oa_ref32 (*query_desktop)(
        void*, oa_ref32 object, int32_t first, int32_t second, int32_t third, int32_t fourth
    ){};
    /// Leaves the match and closes the program.
    void (*leave_windows)(void*){};
    /// Restores the menu display before returning to the menu.
    void (*restore_display)(void*){};
    /// Low byte: nonzero when the match was launched online.
    uint8_t (*launched_online)(void*){};
    /// Prepares the online exit.
    void (*prepare_online_exit)(void*){};
    /// Online session for a stored reference.
    SessionView& (*session)(void*, oa_ref32 ref){};
    /// Posts the 37-byte identity with the service token.
    void (*post_identity)(void*, uint32_t token, const uint8_t* identity){};
    /// Shows the side shields on `object`. `word` is the service-flag dword
    /// shifted right one bit, with its low byte kept to one bit. The shields
    /// routine reads that word's low byte and its top byte.
    void (*show_shields)(void*, oa_ref32 object, uint32_t word){};
    /// Opens the war console on `object`. `side` is the service side. `top`
    /// is the top byte of the service pointer, which is an address, so this
    /// screen passes 0. The flag is 1.
    void (*war_console)(void*, oa_ref32 object, uint8_t side, uint8_t top, int32_t flag){};
    /// Ends the online session.
    void (*logout)(void*){};
    /// Opens the update console.
    void (*open_update_console)(void*){};
    /// Storage for a main menu of `bytes` bytes, or null. The menu asks for 0x99.
    HelpPrefix* (*make_menu)(void*, uint32_t bytes){};
    /// Chooses a skirmish on the main menu.
    void (*choose_skirmish)(void*, HelpPrefix& menu){};
    /// Storage for the surrender dialog of `bytes` bytes, or null. Surrender asks for 0xb8.
    ConfirmDialog* (*make_surrender)(void*, uint32_t bytes){};
    /// Dismisses the in-game view on the mission object. Runs only for answer 4.
    void (*dismiss_view)(void*, oa_ref32 mission){};
    /// Releases a dialog.
    void (*release_dialog)(void*, KingdomsWindow& dialog){};
    /// Window stack, or null when there is none.
    WindowStack* (*window_stack)(void*){};
    /// Focus owner at the top of a non-empty stack.
    oa_ref32 (*focus_owner)(void*, WindowStack& stack){};
    /// Asks that owner about focus. The flag is 0.
    oa_ref32 (*ask_focus)(void*, oa_ref32 owner, KingdomsWindow& dialog, int32_t flag){};
    /// Swaps focus on the window stack. The focus is 0 when the stack is empty.
    void (*swap_focus)(void*, WindowStack& stack, oa_ref32 focus){};
    /// Refreshes the sound page after its controls are bound.
    void (*refresh_sound)(void*, SoundPage& page){};
    /// Stored interface choices.
    InterfaceChoices& (*interface_choices)(void*, oa_ref32 options){};
    /// Reference stored for interface choices.
    oa_ref32 (*keep_choices)(void*, InterfaceChoices& choices){};
    /// Reference stored for the sound block.
    oa_ref32 (*keep_sound)(void*, SoundChoices& choices){};
    /// Opens the local stream used while a help static is built.
    oa_ref32 (*begin_help_stream)(void*){};
    /// Closes that stream.
    void (*close_help_stream)(void*, oa_ref32 stream){};
    /// Releases the confirm dialog. This module's next group owns the body.
    void (*destroy_message_box)(void*, ConfirmDialog& dialog){};
    /// Method table for a panel. The caller supplies the reference.
    oa_ref32 panel_calls{};
    /// Method table for a dialog.
    oa_ref32 dialog_calls{};
    /// Method table for a group.
    oa_ref32 group_calls{};
    /// Method table for a help static.
    oa_ref32 help_calls{};
    /// Method table for the key page.
    oa_ref32 keys_calls{};
    /// Method table for the interface page.
    oa_ref32 interface_calls{};
    /// Method table for the sound page.
    oa_ref32 sound_calls{};
    /// Method table for the surrender dialog.
    oa_ref32 surrender_calls{};
    /// Method table for the main menu.
    oa_ref32 menu_calls{};
    /// Surrender confirmation callback. The caller supplies the reference.
    oa_ref32 on_choice{};
    /// Game view. The program passes 1 and reads an unnamed block, so the caller supplies the size.
    profiles::ViewSize (*view_size)(void*){};
    /// Cursor table. The hold code is the index.
    std::span<const oa_ref32> (*cursors)(void*){};
    /// Window services used to centre a dialog.
    profiles::WindowHooks windows{};
    /// Cursor services used to hold a cursor.
    profiles::CursorHooks cursor{};
    /// Reserves `length` characters on a help line. The flag is 1. Length 0 returns false.
    bool (*reserve_text)(void*, KingdomsStringObject& text, uint32_t length, int32_t flag){};
    /// Characters of a reserved help line, or null when the line holds none.
    char* (*text_of)(void*, const KingdomsStringObject& text){};
    /// Releases a help line through the string owner.
    void (*release_text)(void*, KingdomsStringObject& text){};
    /// Reserves a key phrase of `characters` characters and returns it. A character of a
    /// language pack takes up to four bytes.
    char* (*reserve_phrase)(void*, uint32_t characters){};
    /// Releases a key phrase the string owner reserved.
    void (*release_phrase)(void*, char* text){};
    /// A frame-driven desktop can select a temporary cursor without a synchronous repaint.
    void (*hold_frame_cursor)(void*, uint32_t index){};
    /// Reactivates a retained main menu instead of constructing a new panel.
    void (*restore_menu)(void*){};
};

/// Clears both words of a screen file.
///
/// @param file screen file
/// @return the same file
ScreenFile& clear_screen_file(ScreenFile& file);

/// Clears a screen file and reads the named screen into it.
///
/// @param file screen file
/// @param name screen name
/// @param hooks file and stream calls
/// @return the same file
ScreenFile& open_named_screen_file(ScreenFile& file, const char* name, const ScreenHooks& hooks);

/// Closes the stream and releases the screen bytes.
///
/// @param file screen file
/// @param hooks stream and storage calls
void close_screen_file(ScreenFile& file, const ScreenHooks& hooks);

/// Reads `guis\` plus the name. A missing file stops the program.
///
/// @param file screen file
/// @param name screen name
/// @param hooks file and stream calls
void read_screen_file(ScreenFile& file, const char* name, const ScreenHooks& hooks);

/// Copies the text and returns the value that follows `keyword`.
///
/// Matching ignores letter case. The words are separated by `#`. No match
/// clears the first byte and returns `scratch`.
///
/// @param scratch 128-byte line
/// @param keyword word to find
/// @param text help line
/// @return the following value, or `scratch` when the word is absent
char* help_keyword_token(char* scratch, const char* keyword, const char* text);

/// Presses and releases a control at its origin.
///
/// A null control does nothing.
///
/// @param control control to click, or null
/// @param hooks click delivery
void click_control(KingdomsWindow* control, const ScreenHooks& hooks);

/// Builds an empty panel and clears both help lines.
///
/// @param panel panel
/// @param hooks panel construction
/// @return the same panel
HelpPrefix& build_empty_panel(HelpPrefix& panel, const ScreenHooks& hooks);

/// Opens the main menu and prepares its skirmish settings.
/// @param[in,out] menu help text and counters
/// @param hooks menu construction and screen loading
void build_main_menu(ScreenMenuState& menu, const ScreenHooks& hooks);

/// Posts the finished game's identity before marking the session inactive.
/// @param[in,out] session current session
/// @param hooks identity delivery
void post_match_identity(SessionView& session, const ScreenHooks& hooks);

/// Returns to the war console, side shields or update console.
/// @param session current session
/// @param flags launch options for the next screen
/// @param hooks screen creation and logout
/// @return true when the side shields were selected
[[nodiscard]] bool
open_session_screen(const SessionView& session, uint32_t flags, const ScreenHooks& hooks);

/// Builds a panel and loads the named screen file.
///
/// @param panel panel
/// @param name screen name
/// @param flag low byte nonzero keeps a cursor; the high byte marks both lines
/// @param menu help text and counters
/// @param hooks screen calls
/// @return the same panel
HelpPrefix& build_panel_from_file(
    HelpPrefix& panel,
    const char* name,
    uint32_t flag,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Loads a panel and stores the enter and escape help lines.
///
/// @param panel panel
/// @param name screen name
/// @param flag low byte nonzero keeps a cursor
/// @param menu help text
/// @param hooks screen calls
/// @return the same panel
HelpPrefix& ui_submit_help_line(
    HelpPrefix& panel,
    const char* name,
    uint32_t flag,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Clicks the enter or escape control, then forwards the key.
///
/// A null message returns 0.
///
/// @param panel panel
/// @param press key notification, or null
/// @param menu help text
/// @param hooks find, click and key forwarding
/// @return 0 for a null message, otherwise the forwarded result
int32_t activate_help_key(
    HelpPrefix& panel, const KeyPress* press, ScreenMenuState& menu, const ScreenHooks& hooks
);

/// Builds an empty dialog, its brush and the open-count bytes.
///
/// @param dialog dialog
/// @param first low byte counts the dialog; the high byte marks both lines
/// @param second low byte places the dialog when it opens
/// @param third low byte pops focus when it closes
/// @param hooks dialog construction and the brush
/// @return the same dialog
HelpDialog& build_empty_dialog(
    HelpDialog& dialog, uint32_t first, uint32_t second, uint32_t third, const ScreenHooks& hooks
);

/// Builds a dialog and loads the named screen file.
///
/// @param dialog dialog
/// @param name screen name
/// @param first low byte counts the dialog; the high byte marks both lines
/// @param second low byte places the dialog when it opens
/// @param third low byte pops focus when it closes
/// @param game match, read for its phase
/// @param menu counters and help text
/// @param hooks screen calls
/// @return the same dialog
HelpDialog& build_dialog_from_file(
    HelpDialog& dialog,
    const char* name,
    uint32_t first,
    uint32_t second,
    uint32_t third,
    KingdomsGame& game,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Closes a dialog, releases its brush and help lines, and drops the counters.
///
/// @param dialog dialog
/// @param menu counters and help text
/// @param hooks focus, brush and dialog release
void close_dialog(HelpDialog& dialog, ScreenMenuState& menu, const ScreenHooks& hooks);

/// Loads a dialog and stores the enter and escape help lines.
///
/// @param dialog dialog
/// @param name screen name
/// @param game match, read for its phase
/// @param menu counters and help text
/// @param hooks screen calls
/// @return the same dialog
HelpDialog& ui_commit_help_text(
    HelpDialog& dialog,
    const char* name,
    KingdomsGame& game,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Counts a dialog whose parent is not showing, and marks the dialog enabled.
///
/// @param dialog dialog
/// @param menu counters
/// @param hooks parent test
void count_opening_dialog(HelpDialog& dialog, ScreenMenuState& menu, const ScreenHooks& hooks);

/// Clears the output slot, reads a widget if available and closes the screen file.
///
/// @param[out] widget widget reference, zero when the stream has no widget
/// @param name screen name
/// @param hooks file and widget calls
/// @return the same output slot
oa_ref32& open_widget_file(oa_ref32& widget, const char* name, const ScreenHooks& hooks);

/// Builds a group and loads the named screen file.
///
/// @param group group
/// @param name screen name
/// @param hooks group and file calls
/// @return the same group
KingdomsWindow& build_group_box(KingdomsWindow& group, const char* name, const ScreenHooks& hooks);

/// Opens a confirm dialog and writes the looked-up message.
///
/// Bit 0 of `flags` loads Ok.gui, else bit 1 loads OkCancel.gui, else bit 2
/// loads YesNo.gui. The message replaces `\\n` with a new line.
///
/// @param dialog dialog
/// @param game match, read for its phase
/// @param text_id caption key
/// @param flags button set, low byte only
/// @param on_choice stored and not called here
/// @param menu counters and help text
/// @param hooks screen calls
void ui_open_confirm_box(
    ConfirmDialog& dialog,
    KingdomsGame& game,
    const char* text_id,
    uint32_t flags,
    oa_ref32 on_choice,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Replaces each backslash-n pair with a carriage return and a line feed.
///
/// @param text message, changed in place
void expand_help_newlines(char* text);

/// Builds the help static that replaces the loaded help control.
///
/// @param created new static
/// @param replaced loaded help control
/// @param menu help-static count
/// @param hooks static and stream calls
void build_help_static(
    KingdomsWindow& created,
    KingdomsWindow& replaced,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Builds the key-binding page and fills one row for each named key.
///
/// @param page key page
/// @param parent parent searched for the placement guide
/// @param menu help text and phrases
/// @param hooks screen and key-table calls
/// @return the same page
KeyBindingsPage& build_key_bindings(
    KeyBindingsPage& page, KingdomsWindow& parent, ScreenMenuState& menu, const ScreenHooks& hooks
);

/// Adds one key row to the list.
///
/// @param page key page
/// @param key key label, or null on a continued line
/// @param function_text function label
/// @param hooks row and list calls
void ui_fill_key_binding_row(
    KeyBindingsPage& page, const char* key, const char* function_text, const ScreenHooks& hooks
);

/// Collapses runs of space, tab and new lines to one space, and drops a trailing comma.
///
/// @param text label, changed in place
void collapse_key_label(char* text);

/// Returns a new phrase with each word replaced by its display text.
///
/// The string owner reserves the phrase. The caller releases it.
///
/// @param text phrase
/// @param menu counters kept beside the phrase
/// @param hooks caption lookup and the string owner
/// @return the expanded phrase
char* expand_key_phrase(const char* text, ScreenMenuState& menu, const ScreenHooks& hooks);

/// Handles Exit, Restart and Cancel on the leave dialog.
///
/// @param dialog leave dialog
/// @param hit control that was clicked
/// @param game match; the local-lost bit and the restart byte are written
/// @param menu lobby and service flags
/// @param hooks leave, menu and service calls
void ui_handle_leave_match_clicks(
    LeaveDialog& dialog,
    const messages::ControlClick& hit,
    KingdomsGame& game,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Opens the surrender dialog once.
///
/// @param game match
/// @param choice 0 leaves the program, 1 returns to the menu
/// @param menu surrender flag and lobby wording
/// @param hooks surrender storage and screen calls
void open_surrender_once(
    KingdomsGame& game, int32_t choice, ScreenMenuState& menu, const ScreenHooks& hooks
);

/// Builds the surrender confirmation for `choice`.
///
/// @param dialog surrender dialog
/// @param game match, read for its phase
/// @param choice 0 leaves the program, 1 returns to the menu
/// @param menu surrender flag and lobby wording
/// @param hooks screen calls
void ui_confirm_surrender(
    ConfirmDialog& dialog,
    KingdomsGame& game,
    int32_t choice,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Closes the surrender dialog and clears its flag.
///
/// @param dialog surrender dialog
/// @param game match, read for its phase
/// @param menu surrender flag
/// @param hooks cursor, desktop and message-box release
void close_surrender_dialog(
    ConfirmDialog& dialog, KingdomsGame& game, ScreenMenuState& menu, const ScreenHooks& hooks
);

/// Leaves for the program or the main menu when the answer is 4.
///
/// @param answer confirmation answer
/// @param game match; the local-lost bit is written for choice 0
/// @param menu surrender choice
/// @param hooks menu and leave calls
void ui_return_to_main_menu(
    int32_t answer, KingdomsGame& game, ScreenMenuState& menu, const ScreenHooks& hooks
);

/// Binds the interface option controls and writes their values.
///
/// @param page interface page
/// @param parent parent searched for the placement guide
/// @param choices option values
/// @param menu help text
/// @param hooks screen and control calls
/// @return the same page
InterfacePage& ui_bind_interface_options(
    InterfacePage& page,
    KingdomsWindow& parent,
    InterfaceChoices& choices,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

/// Writes the interface sliders, value labels and checkboxes.
///
/// @param page interface page
/// @param hooks slider, label and checkbox calls
void ui_set_ingame_chat_off(InterfacePage& page, const ScreenHooks& hooks);

/// Binds the sound option controls and stores the two magnitudes.
///
/// @param page sound page
/// @param parent parent searched for the placement guide
/// @param choices sound block, stored and not read here
/// @param menu help text
/// @param hooks screen and control calls
/// @return the same page
SoundPage& ui_open_sound_options(
    SoundPage& page,
    KingdomsWindow& parent,
    SoundChoices& choices,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
);

} // namespace oa::kingdoms::ui::frontend::screens
