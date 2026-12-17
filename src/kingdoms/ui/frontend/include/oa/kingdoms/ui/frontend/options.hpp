// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The options dialog and the visual page: screen modes, the option
// checkboxes, and leaving the front end.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

struct OptionsHooks;

/// One display mode. Width, height, then colour depth. Twelve bytes.
struct ScreenMode {
    int32_t width{};
    int32_t height{};
    int32_t depth{};
};

/// The seven option records the dialog edits. The saved set is this layout.
using OptionsRoot = messages::SavedOptionBlocks;

/// The visual options page. A KingdomsPanel, then the block the gui owner fills,
/// then 32 modes, the count, the settings and the nine controls.
#pragma pack(push, 1)

struct VisualPage {
    KingdomsPanel window{};
    uint8_t panel_fields[0x20]{};
    ScreenMode modes[32]{};
    int32_t mode_count{};
    oa_ref32 settings{};
    oa_ref32 slider{};
    oa_ref32 size_label{};
    oa_ref32 show_blood{};
    oa_ref32 show_damage{};
    oa_ref32 shading{};
    oa_ref32 antialiasing{};
    oa_ref32 shadows{};
    oa_ref32 hardware_cursor{};
    oa_ref32 filtering{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(VisualPage, 0x245);
OA_ASSERT_OFFSET(VisualPage, window, 0);
OA_ASSERT_OFFSET(VisualPage, panel_fields, 0x79);
OA_ASSERT_OFFSET(VisualPage, modes, 0x99);
OA_ASSERT_OFFSET(VisualPage, mode_count, 0x219);
OA_ASSERT_OFFSET(VisualPage, settings, 0x21d);
OA_ASSERT_OFFSET(VisualPage, slider, 0x221);
OA_ASSERT_OFFSET(VisualPage, size_label, 0x225);
OA_ASSERT_OFFSET(VisualPage, show_blood, 0x229);
OA_ASSERT_OFFSET(VisualPage, show_damage, 0x22d);
OA_ASSERT_OFFSET(VisualPage, shading, 0x231);
OA_ASSERT_OFFSET(VisualPage, antialiasing, 0x235);
OA_ASSERT_OFFSET(VisualPage, shadows, 0x239);
OA_ASSERT_OFFSET(VisualPage, hardware_cursor, 0x23d);
OA_ASSERT_OFFSET(VisualPage, filtering, 0x241);

/// Interface page storage. The builder is told this many bytes.
#pragma pack(push, 1)

struct InterfacePage {
    KingdomsWindow window{};
    uint8_t page_fields[0xc5 - 0x79]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(InterfacePage, 0xc5);
OA_ASSERT_OFFSET(InterfacePage, window, 0);

/// Music page storage. The builder is told this many bytes.
#pragma pack(push, 1)

struct MusicPage {
    KingdomsWindow window{};
    uint8_t page_fields[0xb1 - 0x79]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MusicPage, 0xb1);
OA_ASSERT_OFFSET(MusicPage, window, 0);

/// Sound page storage. The builder is told this many bytes.
#pragma pack(push, 1)

struct SoundPage {
    KingdomsWindow window{};
    uint8_t page_fields[0xb5 - 0x79]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SoundPage, 0xb5);
OA_ASSERT_OFFSET(SoundPage, window, 0);

/// The options dialog. The current page reference follows the dialog fields,
/// then the seven option records. Close and position are the window's own.
#pragma pack(push, 1)

struct OptionsDialog {
    KingdomsDialog window{};
    uint8_t dialog_fields[0x28]{};
    oa_ref32 current{};
    OptionsRoot edited{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(OptionsDialog, 0xc1);
OA_ASSERT_OFFSET(OptionsDialog, window, 0);
OA_ASSERT_OFFSET(OptionsDialog, dialog_fields, 0x79);
OA_ASSERT_OFFSET(OptionsDialog, current, 0xa1);
OA_ASSERT_OFFSET(OptionsDialog, edited, 0xa5);
OA_ASSERT_OFFSET(OptionsDialog, edited.interface_options, 0xb1);
OA_ASSERT_OFFSET(OptionsDialog, edited.music, 0xb5);
OA_ASSERT_OFFSET(OptionsDialog, edited.sound, 0xb9);
OA_ASSERT_OFFSET(OptionsDialog, edited.visual, 0xbd);

/// Display lock. The bytes belong to the display module.
struct DisplayLock {
    uint8_t held{};
};

/// The display object. The cursor byte follows the display module's block.
/// The bytes before it belong to the display module.
struct DisplayObject {
    uint8_t block_before_cursor[0x1c]{};
    uint8_t cursor_on{};
};

OA_ASSERT_OFFSET(DisplayObject, cursor_on, 0x1c);

/// Desktop lock. The bytes belong to the desktop.
struct GuiLock {
    uint8_t held{};
};

/// Scratch cleared before the player leaves a match. 0x58 words, then one
/// more word of 16 bits. The record ends on that half word.
#pragma pack(push, 1)

struct LeaveMatchScratch {
    uint32_t words[0x58]{};
    uint16_t tail{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(LeaveMatchScratch, 0x162);
OA_ASSERT_OFFSET(LeaveMatchScratch, tail, 0x160);

/// Calls the options screens do not make themselves.
///
/// An unset call ends the program and names the call.
///
/// The widget module binds `find_child` (the shared `window_find_named`),
/// `window_named` (the shared `window_is_named`), `set_parent` (the shared
/// `window_set_parent`), `move_to` (the shared `window_move_to`),
/// `set_slider_index` (the shared `slider_set_index`), `set_slider_limit`,
/// `set_caption`. The block allocator and its references are `store`, the
/// same role as the message screens' option store: it issues a reference
/// when it allocates a block and resolves it later.
/// `window_set_state` takes the toolkit's window record, so a state is stored
/// here when it lies inside the count. A slider's index is its `value`.
///
/// The display module binds the display lock, the mode list and the hardware
/// cursor. The desktop binds the gui lock and `find_named_window`. The menu
/// file loader binds the page and dialog files, the dialog close, and the
/// edited-options prepare, copy, save and release. The settings owner binds
/// the screen-size store, applying a visual record, and the sound, music and
/// speed writes. The text table binds the confirm lookup. The confirm dialog
/// binds opening that question. The interface, music and sound pages bind
/// their own construction in the block given to them and return the page. A
/// visual page is built here in a block of the store, and the visual page's
/// method word is `visual_methods`. The platform binds
/// the cursor clip. The online report binds that call. The net lobby binds
/// dropping seats and the reject text. The net transport binds leaving the
/// session. The in-game screen binds finding its panel. The exit explainer
/// binds preparing the exit and showing the explanation.
///
/// `filters_offered` is the one byte the render options keep. The caller
/// passes it; these routines do not call out for it.
///
/// `list_modes` writes modes and returns how many it wrote. More than 32 ends
/// the program. `move_to` stores the position it is given into the window's
/// `left` and `top`. `set_hardware_cursor` may change `cursor_on`.
/// `window_named` returns a nonzero low byte on a match.
/// `make_interface_page`, `make_music_page` and `make_sound_page` return the
/// page, or zero when the page was not built. `open_confirm` returns the box,
/// or null when it was not built. `reject_text` returns the line `explain`
/// then shows.
struct OptionsHooks {
    /// The block allocator and the table of the references it gives. The records the options screens
    /// read through a reference, and the pages and the box they allocate, are in this store.
    messages::OptionStore store{};
    /// The visual page's method table, stored in the page's first word when the page is bound.
    /// Declining the hardware cursor casts only a window that carries this word. The widget module owns it.
    oa_ref32 visual_methods{};
    /// Builds the visual page's base. The menu file loader binds this.
    void (*prepare_page)(VisualPage& page){};
    /// Loads the visual page file. `flag` is the file mode. The menu file loader binds this.
    void (*load_page_file)(VisualPage& page, const char* file, int32_t flag){};
    /// Finds a named child. Returns zero when the child is absent. Shared `window_find_named`; the widget module binds this.
    oa_ref32 (*find_child)(KingdomsWindow& parent, const char* control_name, const char* kind){};
    /// Parents one window to another. Shared `window_set_parent`; the widget module binds this.
    void (*set_parent)(KingdomsWindow& child, KingdomsWindow& parent){};
    /// Moves a window. Shared `window_move_to`; the widget module binds this.
    void (*move_to)(KingdomsWindow& window, int32_t x, int32_t y){};
    /// Takes the display lock and returns it. The display module binds this.
    DisplayLock* (*fetch_lock)(){};
    /// Enters the display lock and returns the display object. The display module binds this.
    DisplayObject* (*acquire_display)(DisplayLock* lock){};
    /// Writes modes and returns how many. The display module binds this.
    int32_t (*list_modes)(DisplayObject* display, ScreenMode* modes){};
    /// Sets the slider's last index. A range below 1 leaves the slider. The widget module binds this.
    void (*set_slider_limit)(KingdomsWindow& slider, int32_t range){};
    /// Leaves the display lock. The display module binds this.
    void (*release_display)(DisplayLock* lock){};
    /// Stores a screen size on the visual settings. The settings record binds this.
    void (*store_screen_size)(messages::VisualSettings& settings, int32_t width, int32_t height){};
    /// Moves the slider to `index`. Shared `slider_set_index`; the widget module binds this.
    void (*set_slider_index)(KingdomsWindow& slider, int32_t index){};
    /// Sets a label's text. `flag` is passed on. The widget module binds this.
    void (*set_caption)(KingdomsWindow& label, const char* text, int32_t flag){};
    /// Nonzero when the control carries `control_name`. Shared `window_is_named`; the widget module binds this.
    uint8_t (*window_named)(oa_ref32 control, const char* control_name){};
    /// Turns the hardware cursor on or off. May change `cursor_on`. The display module binds this.
    void (*set_hardware_cursor)(DisplayObject* display, int32_t enabled){};
    /// Applies one visual record. The settings record binds this.
    void (*apply_settings)(messages::VisualSettings& settings){};
    /// Looks up a text key. The text table binds this.
    const char* (*lookup_text)(const char* key){};
    /// Builds the hardware-cursor question in `storage`. Returns the box, or null. The confirm dialog binds this.
    KingdomsMesgBox* (*open_confirm)(
        KingdomsMesgBox& storage,
        int32_t bytes,
        const char* text,
        int32_t kind,
        void (*on_answer)(int32_t answer, uint8_t filters_offered, const OptionsHooks& hooks)
    ){};
    /// Takes the desktop lock and returns it. The desktop binds this.
    GuiLock* (*fetch_gui_lock)(){};
    /// Enters the desktop lock. The desktop binds this.
    GuiLock* (*acquire_gui_lock)(GuiLock* lock){};
    /// Finds a named top-level window. `flag` is passed on. Returns zero when it is absent. The desktop binds this.
    oa_ref32 (*find_named_window)(const char* control_name, int32_t flag){};
    /// Leaves the desktop lock. The desktop binds this.
    void (*release_gui_lock)(GuiLock* lock){};
    /// Loads the options dialog file. The three flags are the file modes. The menu file loader binds this.
    void (*open_options_file)(
        OptionsDialog& dialog, const char* file, int32_t first, int32_t second, int32_t third
    ){};
    /// Prepares the edited option records. The menu file loader binds this.
    void (*prepare_edited)(OptionsRoot& edited){};
    /// Copies option records from `source` onto `dest`. The menu file loader binds this.
    void (*copy_options)(OptionsRoot& dest, const OptionsRoot& source){};
    /// Builds the interface page in the block `storage`. `bytes` is the size asked for. Returns the page, or zero.
    oa_ref32 (*make_interface_page)(
        oa_ref32 storage,
        int32_t bytes,
        OptionsDialog& dialog,
        messages::InterfaceSettings& settings
    ){};
    /// Builds the music page in the block `storage`. `bytes` is the size asked for. Returns the page, or zero.
    oa_ref32 (*make_music_page)(
        oa_ref32 storage, int32_t bytes, OptionsDialog& dialog, messages::MusicSettings& settings
    ){};
    /// Builds the sound page in the block `storage`. `bytes` is the size asked for. Returns the page, or zero.
    oa_ref32 (*make_sound_page)(
        oa_ref32 storage, int32_t bytes, OptionsDialog& dialog, messages::SoundSettings& settings
    ){};
    /// Refreshes an interface, music or sound page. The visual page is refreshed here instead.
    void (*refresh_page)(KingdomsWindow& page){};
    /// Applies the sound loudness. The sound record binds this.
    void (*apply_sound)(messages::SoundSettings& sound, int32_t level){};
    /// Restores the music mark. Only the low byte is stored. The music record binds this.
    void (*restore_music)(messages::MusicSettings& music, uint8_t mark){};
    /// Applies the music loudness. The music record binds this.
    void (*apply_music)(messages::MusicSettings& music, int32_t level){};
    /// Sends the interface speed. `flag` is passed on. The interface record binds this.
    void (*send_speed)(messages::InterfaceSettings& settings, int32_t speed, int32_t flag){};
    /// Releases the edited option records. The menu file loader binds this.
    void (*release_edited)(OptionsRoot& edited){};
    /// Closes the options dialog. The menu file loader binds this.
    void (*close_dialog)(OptionsDialog& dialog){};
    /// Saves the live option records. The menu file loader binds this.
    void (*save_options)(OptionsRoot& live){};
    /// Releases the cursor clip. The platform binds this.
    void (*release_clip)(){};
    /// A shell which owns its event loop handles the shutdown request after
    /// the current dispatch. Without one, the standalone front end exits.
    void (*request_shutdown)(void*, int32_t){};
    /// Reports an online result. The online report binds this.
    void (*report_online)(int32_t kind, int32_t detail){};
    /// Drops live seats. The net lobby binds this.
    void (*drop_live_seats)(){};
    /// Leaves the network session. The net transport binds this.
    void (*leave_session)(uint8_t* session){};
    /// Finds the in-game panel. The in-game screen binds this.
    void (*find_ingame_panel)(){};
    /// Prepares the exit. The two values are passed on. The exit explainer binds this.
    void (*prepare_exit)(int32_t first, int32_t second){};
    /// The line for a reject code. The net lobby binds this.
    const char* (*reject_text)(int32_t code){};
    /// Shows the exit explanation. A null line shows the empty explanation. The exit explainer binds this.
    void (*explain)(const char* text){};
    /// Optional window-size chooser for the software page, including Desktop.
    /// Without it the display supplies the page's fixed list of modes.
    void (*show_sizes)(void* context, VisualPage& page, bool changed){};
};

/// Binds the visual options page: builds its base and stores the visual
/// page's method word, loads its file, parents it to the placeholder, keeps the modes that are 16-bit and at least 640 by 480,
/// and hides the hardware filters when they are not offered.
///
/// Modes past the kept count are left as they were. The slider's range is
/// one less than the kept count, including when none were kept.
///
/// @param page page to bind
/// @param parent window that holds the placeholder
/// @param settings visual choices the page shows
/// @param filters_offered the render options' byte; zero hides the hardware filters
/// @param hooks calls this routine does not make itself
/// @return the same page
/// @quirk A mode list longer than 32 ends the program
VisualPage& ui_bind_visual_options(
    VisualPage& page,
    KingdomsWindow& parent,
    oa_ref32 settings,
    uint8_t filters_offered,
    const OptionsHooks& hooks
);

/// Refreshes the whole visual page: the size label, the slider and every
/// checkbox.
///
/// When the current size is not a kept mode, stores 640 by 480 and shows the
/// first mode's label. An empty list still labels that first mode.
///
/// @param page page to refresh
/// @param filters_offered the render options' byte; nonzero also shows the hardware filters
/// @param hooks calls this routine does not make itself
/// @quirk The label is the listed mode, even after the size was stored as 640 by 480
void ui_format_screen_size(VisualPage& page, uint8_t filters_offered, const OptionsHooks& hooks);

/// Handles one click on the visual page.
///
/// Each named control is its own branch and returns. An unnamed event of
/// kind 0 clears the hardware cursor and refreshes. Any other unnamed event
/// changes nothing.
///
/// @param page page that was clicked
/// @param event click, including the control that was hit
/// @param filters_offered the render options' byte, passed on to the refresh
/// @param hooks calls this routine does not make itself
/// @quirk A checkbox value other than 0 or 1 is turned off, because any nonzero value counts as on
void ui_apply_visual_defaults(
    VisualPage& page,
    const messages::ControlClick& event,
    uint8_t filters_offered,
    const OptionsHooks& hooks
);

/// Answers the hardware-cursor question. Answer 2 turns that cursor off and
/// refreshes the visual page. Any other answer returns.
///
/// @param answer the question's answer
/// @param filters_offered the render options' byte, passed on to the refresh
/// @param hooks calls this routine does not make itself
/// @quirk Only answer 2 declines the cursor
void ui_select_visual_page(int32_t answer, uint8_t filters_offered, const OptionsHooks& hooks);

/// Opens the options dialog, copies the live options, and shows the
/// interface section with its radio selected.
///
/// `saved_mark` receives the live music mark, so cancel can put it back.
///
/// @param dialog dialog to open
/// @param live options the dialog copies
/// @param[out] saved_mark music mark saved for cancel
/// @param hooks calls this routine does not make itself
/// @return the same dialog
OptionsDialog& ui_open_options(
    OptionsDialog& dialog, OptionsRoot& live, uint8_t& saved_mark, const OptionsHooks& hooks
);

/// Applies the live options as the dialog closes.
///
/// While a battle is showing, copies the visual size into `shown_width` and
/// `shown_height`. Those two values are not fields of the match record yet:
/// the match record's owner is asked to split them out of the block that
/// follows the mission script.
///
/// @param dialog dialog that is closing
/// @param game match record
/// @param live options that are applied
/// @param[out] shown_width width copied while a battle is showing
/// @param[out] shown_height height copied while a battle is showing
/// @param hooks calls this routine does not make itself
void ui_apply_closed_options(
    OptionsDialog& dialog,
    oa::kingdoms::KingdomsGame& game,
    OptionsRoot& live,
    int32_t& shown_width,
    int32_t& shown_height,
    const OptionsHooks& hooks
);

/// Opens one options section, or accepts or cancels the dialog.
///
/// A section replaces the current page and still falls through to the accept
/// and cancel checks. Accept copies the edited options back, saves them,
/// closes the dialog and returns. Cancel restores the saved music mark and
/// closes the dialog.
///
/// @param dialog options dialog
/// @param event click, including the control that was hit
/// @param live options accept writes and cancel restores
/// @param saved_mark music mark saved when the dialog opened
/// @param filters_offered the render options' byte, used when the visual page is built
/// @param hooks calls this routine does not make itself
void ui_open_options_section(
    OptionsDialog& dialog,
    const messages::ControlClick& event,
    OptionsRoot& live,
    uint8_t& saved_mark,
    uint8_t filters_offered,
    const OptionsHooks& hooks
);

/// Clears the leave-match scratch: every word, then the trailing half word.
///
/// @param block scratch to clear
void ui_clear_leave_match(LeaveMatchScratch& block);

/// Leaves the front end.
///
/// Releases the cursor clip. A match that is still at the front end ends the
/// process and does not continue. Sending enabled reports online, drops live
/// seats and leaves the session. A battle finds the in-game panel. The local
/// link is then marked lost, and the local seat's send block is explained, or
/// an empty line when that block is clear.
///
/// @param game match record
/// @param hooks calls this routine does not make itself
/// @quirk Ending the process does not return
void ui_exit_front(oa::kingdoms::KingdomsGame& game, const OptionsHooks& hooks);

OA_ASSERT_SIZE(ScreenMode, 12);

namespace options {

/// Names of this group that have no body yet.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace options

} // namespace oa::kingdoms::ui::frontend
