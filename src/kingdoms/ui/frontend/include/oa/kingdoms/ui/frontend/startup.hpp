// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opening the menus: which typed paths are kept, the widget line, the sound
// loader, the front end itself, and the rendering-device list.
#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

struct RenderDeviceList;

/// One line of widget text. A null replacement leaves the line as it is.
struct WidgetLabel {
    std::string text{};
};

/// Sound handler. Only the loader is stored; the words beside it stay put.
struct SoundHandler {
    uint32_t before = 0;
    void* loader = nullptr;
    uint32_t after = 0;
};

/// Menu root created while the front end opens. `speed` is what the speed
/// snap receives after the root is created.
struct MenuRoot {
    uint8_t carried[12]{};
    void* speed = nullptr;
    uint8_t tail[12]{};
};

/// Font set created for the menus. The front end passes it on; it does not
/// read the bytes.
struct FontSet {
    uint8_t carried[56]{};
};

/// Method table stored on the main menu after its file is loaded.
struct MainMenuMethods {};

/// Main menu. The method table is stored after the menu file is loaded and
/// before the skirmish choice.
struct MainMenu {
    const MainMenuMethods* methods = nullptr;
    uint8_t carried[153]{};
};

/// Battle menu opened after a game is joined.
struct BattleMenu {
    uint8_t carried[436]{};
};

/// Desktop size read for the bold face. Width then height.
struct DesktopSize {
    uint8_t carried[12]{};
    int32_t width = 0;
    int32_t height = 0;
};

/// Values the front end reads that are not fields of the match record.
///
/// A null name is stored as empty. `entered` nonzero opens the console
/// instead of the main menu. `skip_logo` nonzero leaves the logo unplayed.
/// `join_words` are the four values passed when a listed game is joined.
/// `cursor_token` is forwarded as one value. `movie_player` receives the
/// logo movie.
struct FrontendBootInput {
    const char* player_name = nullptr;
    const char* listed_name = nullptr;
    uint8_t entered = 0;
    uint8_t skip_logo = 0;
    uint32_t join_words[4]{};
    uint32_t cursor_token = 0;
    void* movie_player = nullptr;
};

/// What opening the front end keeps beside the match record.
///
/// `input_bytes` is the 33-byte block whose last byte is cleared. It is not
/// written into the match record: that slot is a reference, and the block is
/// storage. `player_name` and `listed_name` hold at most 16 characters.
/// `join_word` gains its low bit when a listed game is joined. `hud_anchor`
/// is the byte whose address is passed with the mission object. The view
/// pair is stored and then copied. `sea_mark` and `movie_hold` are cleared.
/// The four objects are owned here.
struct FrontendBootState {
    std::unique_ptr<uint8_t[]> input_bytes{};
    char player_name[17]{};
    char listed_name[17]{};
    uint16_t join_word = 0;
    uint8_t hud_anchor = 0;
    int32_t view_width = 0;
    int32_t view_height = 0;
    int32_t saved_view_width = 0;
    int32_t saved_view_height = 0;
    uint8_t sea_mark = 0;
    int32_t movie_hold[3]{};
    std::unique_ptr<MenuRoot> menu_root{};
    std::unique_ptr<FontSet> fonts{};
    std::unique_ptr<MainMenu> main_menu{};
    std::unique_ptr<BattleMenu> battle_menu{};
};

/// Calls opening the front end does not make itself.
///
/// An unset call ends the program and names the call. Binders, in call order:
/// the menu root, the two forwards, the font bind, the mission forward, the
/// entered-flag clear, the dialogue and the menu file are this module and are
/// not declared yet. Prepare, the desktop and the platform window are the
/// platform layer. The view size, the named movie, the movie player and the
/// logo are the video module. The net clear, the join explanation and the
/// skirmish choice are the network transport. The directory scan and the unit
/// files are the definition loader. The speed snap is the simulation. Effect
/// art and cursors are the screen runtime. The audio report is audio. Packet
/// fields and the lobby names are the network records. Status labels are the
/// console. Render info and the palette replace are the renderer. The three
/// definition loads are the definition tables. The palette key and path are
/// the file layer and the virtual file layer. Font reload, the bold face and
/// the text lock are the text module. Music is the music module. The cursor
/// token and the anchor are the heads-up display. The session is the online
/// service. The step mark, the scheduled step and the join report are the
/// runtime helper that stores them. The console open is the online console.
/// The battle menu is the lobby.
///
/// `create_menu_root` and `create_fonts` return the storage they were given.
/// `read_desktop` returns the size just read. `load_palette_file` returns
/// storage this routine releases after the font reload and the palette
/// replace. `schedule_step` receives `ui_boot_scheduled_step` and 0.
/// `lobby_names` returns 0 when no listed game is waiting. `explain_join`
/// returns 0 when the join failed. `construct_menu` is followed by the method
/// table, then `choose_skirmish`. Width and height passed to `load_bold` are
/// the desktop size.
struct FrontendBootHooks {
    void* context = nullptr;
    MenuRoot* (*create_menu_root)(void* context, MenuRoot* storage) = nullptr;
    void (*prepare)(void* context) = nullptr;
    int32_t (*view_width)(void* context) = nullptr;
    int32_t (*view_height)(void* context) = nullptr;
    void (*clear_net)(void* context, int32_t value) = nullptr;
    void (*play_named)(void* context, int32_t value) = nullptr;
    void (*scan_base)(void* context, char* base_dir) = nullptr;
    void (*snap_speed)(void* context, void* speed) = nullptr;
    void (*load_effect_art)(void* context) = nullptr;
    void (*report_audio)(void* context) = nullptr;
    void (*alloc_movie_player)(void* context) = nullptr;
    void (*init_packets)(void* context, oa::kingdoms::KingdomsMessage* messages) = nullptr;
    void (*register_labels)(void* context) = nullptr;
    void (*read_render_info)(void* context) = nullptr;
    void (*load_defs_a)(void* context) = nullptr;
    void (*load_defs_b)(void* context) = nullptr;
    void (*load_defs_c)(void* context) = nullptr;
    void (*start_unit_files)(void* context) = nullptr;
    FontSet* (*create_fonts)(void* context, FontSet* storage) = nullptr;
    uint32_t (*compose_palette)(
        void* context, char* buffer, const char* directory, const char* name, const char* kind
    ) = nullptr;
    void (*build_path)(
        void* context,
        uint32_t key,
        char* buffer,
        const char* directory,
        const char* name,
        const char* kind
    ) = nullptr;
    std::unique_ptr<uint8_t[]> (*load_palette_file)(void* context, char* path, int32_t mode) =
        nullptr;
    void (*reload_fonts)(void* context, FontSet* fonts, uint8_t* file) = nullptr;
    void (*replace_palette)(void* context, uint8_t* file, int32_t origin, int32_t count) = nullptr;
    void* (*platform_object)(void* context) = nullptr;
    DesktopSize* (*read_desktop)(void* context, void* platform) = nullptr;
    void (*load_bold)(
        void* context, FontSet* fonts, int32_t left, int32_t top, int32_t width, int32_t height
    ) = nullptr;
    void (*forward_anims)(void* context, FontSet* fonts, const char* path) = nullptr;
    void* (*text_lock)(void* context) = nullptr;
    void (*bind_fonts)(void* context, void* lock, FontSet* fonts) = nullptr;
    void (*load_cursors)(void* context) = nullptr;
    void (*load_music)(void* context) = nullptr;
    void (*platform_window)(void* context) = nullptr;
    void (*cursor_token)(void* context, uint32_t token) = nullptr;
    void (*forward_mission)(void* context, FontSet* fonts, uint32_t mission_object) = nullptr;
    void (*forward_sounds)(void* context, FontSet* fonts, const char* path) = nullptr;
    void (*open_dialogue)(void* context) = nullptr;
    void (*release_platform)(void* context, void* platform) = nullptr;
    void (*alloc_session)(void* context) = nullptr;
    void (*mark_step)(void* context, int32_t mark) = nullptr;
    void (*schedule_step)(void* context, void (*step)(), int32_t value) = nullptr;
    int32_t (*lobby_names)(void* context) = nullptr;
    int32_t (*explain_join)(
        void* context,
        uint32_t first,
        uint32_t second,
        uint32_t third,
        uint32_t fourth,
        uint32_t seat,
        int32_t tail
    ) = nullptr;
    void (*report_join)(void* context, const char* text) = nullptr;
    void (*open_hud)(void* context, uint32_t mission_object, uint8_t* anchor) = nullptr;
    void (*clear_entered)(void* context, int32_t value) = nullptr;
    void (*open_console)(void* context) = nullptr;
    void (*construct_menu)(void* context, MainMenu* menu, const char* file, int32_t flag) = nullptr;
    void (*choose_skirmish)(void* context, MainMenu* menu) = nullptr;
    void (*play_logo)(void* context, void* movie_player, const char* path) = nullptr;
    void (*open_battle)(void* context, BattleMenu* menu, int32_t kind, int32_t flag) = nullptr;
    void (*finish)(void* context, int32_t value) = nullptr;
};

namespace startup {

/// Names of this group that have no body yet.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace startup

/// Accepts a drive path: a letter, a colon, a backslash, then letters,
/// digits, or the saved marks. Anything else is refused, including an empty
/// line.
///
/// @param text path the player typed
/// @return true when the whole text is that kind of path
[[nodiscard]] bool ui_accept_path_character(const char* text);

/// Copies `text` onto the widget when the characters differ.
///
/// Comparison keeps case. A null text leaves the widget alone.
///
/// @param widget widget whose line may change
/// @param text replacement, or null to leave the line
void ui_copy_widget_string(WidgetLabel& widget, const char* text);

/// Replaces the widget line when the text differs, ignoring letter case.
///
/// A longer text is kept as typed. A null text leaves the widget alone.
///
/// @param widget widget whose line may change
/// @param text replacement, or null to leave the line
void ui_replace_widget_text(WidgetLabel& widget, const char* text);

/// Stores the loader on the sound handler.
///
/// @param handler handler that receives the loader
/// @param loader loader to store; may be null
void ui_set_sound_loader(SoundHandler& handler, void* loader);

/// Step scheduled while the front end opens. Calling it ends the program:
/// the step is stored for the scheduler and is not run here.
void ui_boot_scheduled_step();

/// Method table stored on the main menu.
///
/// @return the table
[[nodiscard]] const MainMenuMethods& main_menu_methods();

/// Opens the front end: the main menu and the logo movie, the console when
/// the player is already inside, or the join path when a listed game is
/// waiting.
///
/// The match restart, the movie index and the mission script are cleared.
/// Joining sets the send bit and keeps every other bit. A failed join reports
/// "Unable to join game" and stops. A joined game opens the battle menu.
/// Each path ends once.
///
/// @param game match record
/// @param state names, view size and objects kept beside the match
/// @param input names, flags and the movie player
/// @param hooks calls this routine does not make itself
void ui_boot_frontend(
    oa::kingdoms::KingdomsGame& game,
    FrontendBootState& state,
    const FrontendBootInput& input,
    const FrontendBootHooks& hooks
);

/// How the device list walks. `more` returns 0 when the walk is finished.
/// `kind` is the text before the colon and `label` is the text after it.
struct RenderDeviceOps {
    int32_t (*more)(RenderDeviceList* list) = nullptr;
    const char* (*kind)(RenderDeviceList* list) = nullptr;
    const char* (*label)(RenderDeviceList* list) = nullptr;
};

/// Device list shown in the chooser. `instance` is passed to the list window.
struct RenderDeviceList {
    const RenderDeviceOps* ops = nullptr;
    void* instance = nullptr;
    void* user = nullptr;
};

/// List window and the device list the chooser is showing. Both are set when
/// the window opens and the device list is cleared when the player confirms
/// or cancels.
struct RenderChoice {
    void* list_window = nullptr;
    RenderDeviceList* devices = nullptr;
};

/// Window calls the device chooser does not make itself.
///
/// An unset call ends the program and names the call. The window layer binds
/// every one of these. `send` carries the list messages. `metrics` writes the
/// average character width. `extent` returns nonzero when `cx` was written.
/// `select_font` returns the font that was current.
struct RenderDialogHooks {
    void* context = nullptr;
    void (*set_title)(void* context, void* window, const char* title) = nullptr;
    void (*client_size)(void* context, void* window, int32_t* right, int32_t* bottom) = nullptr;
    void* (*create_list)(
        void* context,
        void* parent,
        const char* class_name,
        uint32_t style,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        void* instance
    ) = nullptr;
    void (*set_list_id)(void* context, void* list, int32_t index, int32_t id) = nullptr;
    void* (*device_context)(void* context, void* list) = nullptr;
    intptr_t (*send)(void* context, void* list, uint32_t message, uintptr_t word, intptr_t value) =
        nullptr;
    void* (*select_font)(void* context, void* dc, void* font) = nullptr;
    void (*metrics)(void* context, void* dc, int32_t* average) = nullptr;
    int32_t (*extent)(void* context, void* dc, const char* text, int32_t count, int32_t* cx) =
        nullptr;
    void (*release_dc)(void* context, void* list, void* dc) = nullptr;
    void (*end_dialog)(void* context, void* window, intptr_t result) = nullptr;
    void (*destroy_window)(void* context, void* window) = nullptr;
};

/// Fills the rendering-device list, or answers the player's confirm or cancel.
///
/// Message 0x110 titles the window "Choose a rendering device:" and fills a
/// LISTBOX. Each device is "kind: label". The list's horizontal extent is the
/// widest line plus the average character width, and only when that sum is
/// below 2000. Message 0x111 confirms on id 1 or a double click of the list,
/// and cancels on id 2. Any other message returns 0.
///
/// @param window dialog window
/// @param message window message
/// @param parameter command id in the low word and the notice in the high word
/// @param devices device list, stored while the dialog is open
/// @param choice list window and the stored device list
/// @param hooks window calls
/// @return 1 when the dialog handled the message, 0 otherwise
int32_t ui_choose_render_device(
    void* window,
    int32_t message,
    uint32_t parameter,
    RenderDeviceList* devices,
    RenderChoice& choice,
    const RenderDialogHooks& hooks
);

} // namespace oa::kingdoms::ui::frontend
