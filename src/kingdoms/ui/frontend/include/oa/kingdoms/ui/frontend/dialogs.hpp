// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message boxes, the watch prompt, game information, option clicks, the load
// screen, and opening a saved game.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/frontend/reject.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

/// Text lock. The lock calls do not read the bytes.
struct TextLock {
    uint8_t carried[4]{};
};

/// Four sample boxes, each a block of the owner store (`DialogHooks::strings`).
/// The caller releases every box that was created.
struct PlaceholderBoxes {
    oa_ref32 boxes[4]{};
    int count = 0;
};

/// Game-information window. `query` is released when it is set. `page` is the
/// page whose close byte is set before another page replaces it. `clear_pause`
/// drops the pause bit as the window closes.
#pragma pack(push, 1)

struct GameInformation {
    KingdomsWindow window{};
    uint8_t before_query[0x28]{};
    oa_ref32 query{};
    oa_ref32 page{};
    uint8_t clear_pause{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(GameInformation, 0xaa);
OA_ASSERT_OFFSET(GameInformation, window, 0);
OA_ASSERT_OFFSET(GameInformation, before_query, 0x79);
OA_ASSERT_OFFSET(GameInformation, query, 0xa1);
OA_ASSERT_OFFSET(GameInformation, page, 0xa5);
OA_ASSERT_OFFSET(GameInformation, clear_pause, 0xa9);

/// Storage for a settings or key bindings page. The page owner fills its controls.
#pragma pack(push, 1)

struct InformationPage {
    screens::HelpPrefix panel{};
    uint8_t controls[144]{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(InformationPage, 0x129);
OA_ASSERT_OFFSET(InformationPage, panel, 0);
OA_ASSERT_OFFSET(InformationPage, controls, 0x99);

/// Multiplayer control window. Only the method reference is stored here.
struct MultiplayerControl {
    KingdomsWindow window{};
};

/// Watch prompt. It is a message box.
struct WatchPrompt {
    KingdomsMesgBox box{};
};

/// Reject window. `selected` is the id sent with the reject. `owned` is the
/// block the close releases.
#pragma pack(push, 1)

struct RejectPlayer {
    KingdomsWindow window{};
    uint8_t before_selected[0x28]{};
    uint32_t selected{};
    oa_ref32 owned{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(RejectPlayer, 0xa9);
OA_ASSERT_OFFSET(RejectPlayer, window, 0);
OA_ASSERT_OFFSET(RejectPlayer, before_selected, 0x79);
OA_ASSERT_OFFSET(RejectPlayer, selected, 0xa1);
OA_ASSERT_OFFSET(RejectPlayer, owned, 0xa5);

/// Dialogue file. The opener creates it and drops it before returning.
using Dialogue = screens::HelpDialog;
using FrontMenu = screens::HelpPrefix;

/// What a failed saved game leaves open: blocks of the owner store
/// (`DialogHooks::strings`), 0 for none. The caller releases both.
struct SavedGameOutput {
    oa_ref32 menu{};
    oa_ref32 notice{};
};

/// Folder and the two objects a saved-game name is built from.
struct SavedGameInput {
    const char* folder = nullptr;
    void* name_source = nullptr;
    void* name_slot = nullptr;
};

using MatchOptions = KingdomsMatchSettings;

/// Campaign book. `name` null is treated as an empty name.
struct BookRef {
    const char* name = nullptr;
};

using InterfaceMenu = screens::InterfacePage;
using SoundMenu = screens::SoundPage;

/// Music options page. `scale` and `divisor` are 127 and 100.
#pragma pack(push, 1)

struct MusicMenu {
    KingdomsWindow window{};
    uint8_t before_options[0x20]{};
    oa_ref32 options{};
    oa_ref32 volume{};
    oa_ref32 music_on{};
    oa_ref32 caption{};
    float scale{};
    float divisor{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MusicMenu, 0xb1);
OA_ASSERT_OFFSET(MusicMenu, window, 0);
OA_ASSERT_OFFSET(MusicMenu, before_options, 0x79);
OA_ASSERT_OFFSET(MusicMenu, options, 0x99);
OA_ASSERT_OFFSET(MusicMenu, volume, 0x9d);
OA_ASSERT_OFFSET(MusicMenu, music_on, 0xa1);
OA_ASSERT_OFFSET(MusicMenu, caption, 0xa5);
OA_ASSERT_OFFSET(MusicMenu, scale, 0xa9);
OA_ASSERT_OFFSET(MusicMenu, divisor, 0xad);

/// Load screen. The lower line is released after the upper line. `movie`
/// begins at the player the frame call steps.
#pragma pack(push, 1)

struct LoadScreen {
    KingdomsWindow window{};
    KingdomsStringObject lower{};
    KingdomsStringObject upper{};
    int32_t movie_frames{};
    KingdomsMoviePlayer movie{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(LoadScreen, 0xb9);
OA_ASSERT_OFFSET(LoadScreen, window, 0);
OA_ASSERT_OFFSET(LoadScreen, lower, 0x79);
OA_ASSERT_OFFSET(LoadScreen, upper, 0x89);
OA_ASSERT_OFFSET(LoadScreen, movie_frames, 0x99);
OA_ASSERT_OFFSET(LoadScreen, movie, 0x9d);

/// Stage percents that are not named on the match record yet. The two named
/// percents stay on the match. A zero byte is not the current stage.
struct LoadStageMarks {
    uint8_t textures = 0;
    uint8_t map = 0;
    uint8_t terrain = 0;
    uint8_t map_data = 0;
    uint8_t units = 0;
    uint8_t features = 0;
    uint8_t move_info = 0;
};

/// Saved-game path. Longer text is cut to the bytes this holds.
constexpr int k_saved_path_bytes = 256;

/// Calls these routines do not make themselves.
///
/// An unset call ends the program and names the call. `control` resolves a
/// reference to the live control, the same way the message screens do.
/// `interface_of`, `music_of` and `sound_of` resolve a settings reference.
/// `strings` is the owner store: a string block holds the share count followed
/// by the characters, and the boxes, menus, dialogues and pages this group makes
/// are blocks it gives. A hook handed a new block takes it over. The fill stores
/// the answer reference. The screen owner provides the window method references.
struct DialogHooks {
    void* context = nullptr;
    oa_ref32 message_calls{};
    oa_ref32 watch_calls{};
    oa_ref32 info_calls{};
    oa_ref32 multiplayer_calls{};
    oa_ref32 reject_calls{};
    oa_ref32 load_calls{};
    oa_ref32 front_calls{};
    /// Reads the seat's load-list mark through its player-info reference. Required for ready seats.
    uint8_t (*load_mark)(void* context, oa_ref32 player_info){};
    KingdomsWindow& (*control)(void* context, oa_ref32 ref) = nullptr;
    messages::InterfaceSettings& (*interface_of)(void* context, oa_ref32 ref) = nullptr;
    messages::MusicSettings& (*music_of)(void* context, oa_ref32 ref) = nullptr;
    messages::SoundSettings& (*sound_of)(void* context, oa_ref32 ref) = nullptr;
    messages::OptionStore strings{};
    void (*prepare_box)(void* context, KingdomsMesgBox* box, int32_t a, int32_t b, int32_t c) =
        nullptr;
    void (*fill_box)(
        void* context,
        KingdomsMesgBox* box,
        const char* text,
        int32_t kind,
        void (*on_result)(int32_t)
    ) = nullptr;
    void (*tear_down)(void* context, void* dialog) = nullptr;
    Dialogue* (*open_dialogue)(
        void* context, Dialogue* storage, const char* file, int32_t a, int32_t b, int32_t c
    ) = nullptr;
    void (*open_screen)(void* context, void* dialog, const char* file, int32_t flag) = nullptr;
    void (*destroy_node)(void* context, void* dialog) = nullptr;
    void (*discard_dialogue)(void* context, Dialogue* dialogue, int32_t flag) = nullptr;
    void (*discard_window)(void* context, KingdomsWindow* window, int32_t flag) = nullptr;
    /// Presses the named Enter or Escape child, including a missing child.
    void (*press_child)(void* context, KingdomsWindow* child){};
    /// Forwards other keys and returns the handled byte.
    uint8_t (*forward_key)(
        void* context, KingdomsMesgBox* box, const messages::ControlClick* event
    ) = nullptr;
    KingdomsWindow* (*find_widget)(void* context, void* root, const char* name, const char* kind) =
        nullptr;
    uint8_t (*widget_named)(void* context, KingdomsWindow* widget, const char* name) = nullptr;
    uint8_t (*widget_class)(void* context, KingdomsWindow* widget, const char* name) = nullptr;
    KingdomsWindow* (*find_window)(void* context, const char* name, const char* kind) = nullptr;
    const char* (*lookup)(void* context, const char* key) = nullptr;
    void (*set_caption)(void* context, KingdomsWindow* widget, const char* text, int32_t flag) =
        nullptr;
    void (*set_progress)(void* context, KingdomsWindow* widget, int32_t value) = nullptr;
    void (*place_bar)(
        void* context, KingdomsWindow* widget, int32_t left, int32_t top, int32_t wide, int32_t high
    ) = nullptr;
    TextLock* (*text_object)(void* context) = nullptr;
    TextLock* (*bind_text)(void* context, TextLock* lock) = nullptr;
    void (*pop_text)(void* context, TextLock* lock) = nullptr;
    void (*clear_draw)(void* context, TextLock* lock) = nullptr;
    void (*set_draw)(void* context, TextLock* lock) = nullptr;
    void (*seal_text)(void* context, TextLock* lock) = nullptr;
    void (*hide_cursor)(void* context) = nullptr;
    void (*show_cursor)(void* context) = nullptr;
    void (*release_owned)(void* context, oa_ref32 block) = nullptr;
    void (*release_query)(void* context, oa_ref32 block) = nullptr;
    void (*release_buttons)(void* context, LoadScreen* screen) = nullptr;
    void (*reset_movie)(void* context, KingdomsMoviePlayer* movie) = nullptr;
    int32_t (*open_movie)(
        void* context, KingdomsMoviePlayer* movie, const char* path, int32_t left, int32_t top
    ) = nullptr;
    int32_t (*movie_length)(void* context, KingdomsMoviePlayer* movie) = nullptr;
    void (*close_movie)(void* context, KingdomsMoviePlayer* movie) = nullptr;
    void (*step_screen)(void* context, LoadScreen* screen) = nullptr;
    void (*step_movie)(void* context, KingdomsMoviePlayer* movie) = nullptr;
    void (*show_frame)(void* context, KingdomsMoviePlayer* movie, int32_t frame) = nullptr;
    int32_t (*load_percent)(void* context) = nullptr;
    void (*finish_load_setup)(void* context, int32_t value) = nullptr;
    const char* (*map_key)(void* context) = nullptr;
    int32_t (*mission_kind)(void* context, uint32_t mission) = nullptr;
    const char* (*waiting_name)(void* context) = nullptr;
    void (*send_reject)(void* context, uint32_t selected, int32_t code) = nullptr;
    void (*send_speed)(
        void* context, messages::InterfaceSettings* settings, int32_t index, int32_t flag
    ) = nullptr;
    void (*send_music_enabled)(void* context, messages::MusicSettings* settings, int32_t enabled) =
        nullptr;
    void (*send_music_volume)(void* context, messages::MusicSettings* settings, int32_t scaled) =
        nullptr;
    void (*send_sound_volume)(void* context, messages::SoundSettings* settings, int32_t scaled) =
        nullptr;
    void (*restore_interface)(void* context, messages::InterfaceSettings* settings) = nullptr;
    void (*refresh_interface)(void* context, InterfaceMenu* menu) = nullptr;
    void (*restore_music)(void* context, messages::MusicSettings* settings) = nullptr;
    void (*refresh_music)(void* context, MusicMenu* menu) = nullptr;
    void (*restore_sound)(void* context, messages::SoundSettings* settings) = nullptr;
    void (*refresh_sound)(void* context, SoundMenu* menu) = nullptr;
    /// Each page builder takes ownership of the new page and returns its window reference.
    oa_ref32 (*open_briefing)(void* context, screens::HelpPrefix* page, GameInformation* info) =
        nullptr;
    oa_ref32 (*open_settings)(void* context, InformationPage* page, GameInformation* info) =
        nullptr;
    oa_ref32 (*open_keys)(void* context, InformationPage* page, GameInformation* info) = nullptr;
    void (*invoke_answer)(void* context, oa_ref32 answer, int32_t code) = nullptr;
    const char* (*read_saved_name)(void* context, void* source) = nullptr;
    const char* (*compose_saved_name)(void* context, void* slot, const char* read_name) = nullptr;
    uint32_t (*load_script)(void* context, const char* path) = nullptr;
    void (*release_script)(void* context, uint32_t script) = nullptr;
    int32_t (*open_section)(void* context, uint32_t script, const char* name) = nullptr;
    int32_t (*read_number)(void* context, uint32_t script, const char* key, int32_t fallback) =
        nullptr;
    const char* (*read_text)(void* context, uint32_t script, const char* key, int32_t fallback) =
        nullptr;
    int32_t (*has_key)(void* context, uint32_t script, const char* key) = nullptr;
    void (*set_campaign)(void* context, uint32_t mission, const char* campaign) = nullptr;
    int32_t (*mission_ready)(void* context, uint32_t mission) = nullptr;
    int32_t (*mission_exists)(void* context, uint32_t mission, const char* name) = nullptr;
    uint8_t (*count_campaign_files)(void* context) = nullptr;
    uint8_t (*has_iron_plague)(void* context) = nullptr;
    void (*prepare_campaign)(void* context) = nullptr;
    BookRef* (*current_book)(void* context) = nullptr;
    void (*select_book)(void* context, const char* profile, const char* label) = nullptr;
    void (*apply_max_units)(void* context, int32_t value) = nullptr;
    void (*close_battle_window)(void* context) = nullptr;
    void (*choose_skirmish)(void* context, FrontMenu* menu) = nullptr;
    void (*abandon_load)(void* context) = nullptr;
    void (*report_load)(void* context, int32_t value) = nullptr;
    void (*note_skirmish)(void* context) = nullptr;
    void (*watch_answer)(int32_t code) = nullptr;
};

namespace dialogs {

/// Names of this group that have no body yet.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace dialogs

/// Opens the three dialogue files when `open_flag` is nonzero, then drops each
/// one. A zero flag does nothing. A dialogue that cannot be created is still
/// handed to the node release.
///
/// @param open_flag nonzero opens the three files
/// @param hooks screen services and record lookups
void ui_open_player_or_campaign_dialogue(uint8_t open_flag, const DialogHooks& hooks);

/// Creates a message box for `text` and `kind`. The fill stores `on_result`.
///
/// @param[in,out] box box to fill
/// @param text line shown in the box
/// @param kind which buttons the box shows
/// @param on_result passed to the fill, which stores it
/// @param hooks screen services and record lookups
/// @return `box`
KingdomsMesgBox* ui_construct_message_box(
    KingdomsMesgBox& box,
    const char* text,
    int32_t kind,
    void (*on_result)(int32_t),
    const DialogHooks& hooks
);

/// Closes a message box. While the match is in phase 1 or 2, hides the cursor
/// when neither OKCancel nor YesNo is open.
///
/// @param[in,out] box box to close
/// @param game match, read for the phase
/// @param hooks screen services and record lookups
void ui_close_message_box(
    KingdomsMesgBox& box, oa::kingdoms::KingdomsGame& game, const DialogHooks& hooks
);

/// Answers a key in a message box. A handled key takes precedence over shortcuts.
/// The full key word is uppercased before its first byte is compared with the labels.
/// The last matching button wins in the order Yes, Cancel, Ok, then No. A missing button is not a match.
/// Returns 1.
///
/// @param[in,out] box box that holds the answer reference
/// @param event key event; `source` is the character word
/// @param hooks screen services and record lookups
/// @return 1
int32_t ui_message_box_result(
    KingdomsMesgBox& box, const messages::ControlClick& event, const DialogHooks& hooks
);

/// Shows four sample boxes: a version line, a missing map, a fixed paragraph,
/// and one looked-up line. A box that cannot be created is skipped.
///
/// @param[out] made boxes that were created; the caller deletes them
/// @param hooks screen services and record lookups
void ui_show_placeholder_messages(PlaceholderBoxes& made, const DialogHooks& hooks);

/// Closes the game-information window. When `clear_pause` is set, clears the
/// pause bit and leaves every other bit.
///
/// @param[in,out] info window to close
/// @param[in,out] game match whose pause bit may change
/// @param[out] open_flag cleared
/// @param hooks screen services and record lookups
void ui_close_game_information(
    GameInformation& info,
    oa::kingdoms::KingdomsGame& game,
    uint8_t& open_flag,
    const DialogHooks& hooks
);

/// Switches the game-information page. Briefing is accepted only when the
/// widget is also a radio button. Game settings, key bindings, and Ok are the
/// other names. Ok marks the page and the window closed and does not open a
/// page. A page that cannot be created clears the page reference.
///
/// @param[in,out] info window whose page changes
/// @param event click; `source` is the control
/// @param hooks screen services and record lookups
void ui_switch_game_information_page(
    GameInformation& info, const messages::ControlClick& event, const DialogHooks& hooks
);

/// Closes the multiplayer control and clears `open_flag`.
///
/// @param[in,out] control window to close
/// @param[out] open_flag cleared
/// @param hooks screen services and record lookups
void ui_close_multiplayer_control(
    MultiplayerControl& control, uint8_t& open_flag, const DialogHooks& hooks
);

/// Opens the watch prompt. A zero `mode` asks whether to watch, with button
/// kind 4. Any other mode uses the watch-mode line and button kind 1.
///
/// @param[in,out] prompt prompt to fill
/// @param mode zero selects the question, anything else selects watch mode
/// @param[out] open_flag set to 1
/// @param hooks screen services and record lookups
/// @return `prompt`
WatchPrompt* ui_construct_watch_game(
    WatchPrompt& prompt, uint8_t mode, uint8_t& open_flag, const DialogHooks& hooks
);

/// Closes the watch prompt and clears `open_flag`, then closes it as a
/// message box.
///
/// @param[in,out] prompt prompt to close
/// @param game match, read while the message box closes
/// @param[out] open_flag cleared
/// @param hooks screen services and record lookups
void ui_close_watch_game(
    WatchPrompt& prompt,
    oa::kingdoms::KingdomsGame& game,
    uint8_t& open_flag,
    const DialogHooks& hooks
);

/// Closes the reject window. While the match is in phase 1 or 2, hides the
/// cursor, then releases the owned block.
///
/// @param[in,out] reject window to close
/// @param game match, read for the phase
/// @param hooks screen services and record lookups
void ui_close_reject_player(
    RejectPlayer& reject, oa::kingdoms::KingdomsGame& game, const DialogHooks& hooks
);

/// Sends a reject when the widget is named Reject, then marks the window closed.
///
/// @param[in,out] reject window that holds the selected id
/// @param event click; `source` is the control
/// @param hooks screen services and record lookups
void ui_send_reject(
    RejectPlayer& reject, const messages::ControlClick& event, const DialogHooks& hooks
);

/// Applies one interface-options click: defaults, game speed, scroll, text
/// delay, text lines, show chat, or the interface toggle. The first matching
/// name wins.
///
/// @param[in,out] menu page that holds the settings, sliders, and captions
/// @param event click; `source` is the control
/// @param hooks screen services and record lookups
void ui_apply_interface_options(
    InterfaceMenu& menu, const messages::ControlClick& event, const DialogHooks& hooks
);

/// Applies one music-options click: defaults, the music switch, or the volume.
///
/// @param[in,out] menu page that holds the settings and the volume factors
/// @param event click; `source` is the control, and for volume it is the slider
/// @param hooks screen services and record lookups
void ui_apply_music_options(
    MusicMenu& menu, const messages::ControlClick& event, const DialogHooks& hooks
);

/// Applies one sound-options click: defaults, the sound switch, unit sounds,
/// or the volume.
///
/// @param[in,out] menu page that holds the settings and the volume slider
/// @param event click; `source` is the control
/// @param hooks screen services and record lookups
void ui_apply_sound_options(
    SoundMenu& menu, const messages::ControlClick& event, const DialogHooks& hooks
);

/// Builds the load screen: hides eight player rows, sets the main bar, and
/// opens the load movie when the animated control accepts it.
///
/// @param[in,out] screen screen to fill
/// @param hooks screen services and record lookups
/// @return `screen`
LoadScreen* ui_build_load_screen(LoadScreen& screen, const DialogHooks& hooks);

/// Closes the load screen, shows the cursor, closes the movie, and releases
/// the two lines.
///
/// @param[in,out] screen screen to close
/// @param hooks screen services and record lookups
void ui_close_load_screen(LoadScreen& screen, const DialogHooks& hooks);

/// Writes the load line from the highest stage whose byte is nonzero, then
/// the percent and the multiplayer line.
///
/// @param[in,out] screen load screen whose widgets are found
/// @param game match percents and the local seat
/// @param stages unnamed stage bytes; a zero byte is skipped
/// @param hooks screen services and record lookups
void ui_set_load_status(
    LoadScreen& screen,
    oa::kingdoms::KingdomsGame& game,
    const LoadStageMarks& stages,
    const DialogHooks& hooks
);

/// Shows the first eight occupied seats with status 3 and a player-info mark of 1.
/// Numbers the visible rows consecutively in seat order in multiplayer games.
///
/// @param[in,out] screen load screen whose widgets are found
/// @param game seats
/// @param hooks screen services and record lookups
void ui_fill_player_progress(
    LoadScreen& screen, oa::kingdoms::KingdomsGame& game, const DialogHooks& hooks
);

/// Advances the load movie by the current percent of its length. The frame is
/// at least 1 and at most the movie length. Returns 1. A movie length of 0
/// still returns 1 and does not seek.
///
/// @param[in,out] screen screen that holds the movie
/// @param hooks screen services and record lookups
/// @return 1
int32_t ui_present_load_movie_frame(LoadScreen& screen, const DialogHooks& hooks);

/// Opens a saved game from `input` into `saved_path`. Returns 1 when the
/// battle is opened. Returns 0 when the script or the mission is missing, the
/// campaign needs the expansion, or the save cannot be used. The link bit is
/// set before the load and cleared only when this returns 0.
///
/// @param[in,out] game match the save is loaded into
/// @param input folder and the two name objects
/// @param[out] saved_path path buffer; text past its last byte is cut
/// @param[in,out] options rules read from the save
/// @param profile_name player name passed when a campaign book changes; null is empty
/// @param[out] output menu and notice left open on failure; the caller deletes them
/// @param hooks screen services and record lookups
/// @return 1 when the battle opens, otherwise 0
int32_t ui_open_main_menu(
    oa::kingdoms::KingdomsGame& game,
    const SavedGameInput& input,
    char (&saved_path)[k_saved_path_bytes],
    MatchOptions& options,
    const char* profile_name,
    SavedGameOutput& output,
    const DialogHooks& hooks
);

} // namespace oa::kingdoms::ui::frontend
