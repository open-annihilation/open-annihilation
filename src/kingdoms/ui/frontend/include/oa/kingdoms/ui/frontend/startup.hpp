// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drive paths and front-end startup.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend {

#pragma pack(push, 1)

/// Seven references to saved option blocks. The fourth points to the
/// interface options, which hold the target and live game speeds.
struct SavedOptions {
    oa_ref32 before_speed[3]{};
    oa_ref32 speed_options = 0;
    oa_ref32 after_speed[3]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SavedOptions, 0x1c);
OA_ASSERT_OFFSET(SavedOptions, before_speed, 0);
OA_ASSERT_OFFSET(SavedOptions, speed_options, 0xc);
OA_ASSERT_OFFSET(SavedOptions, after_speed, 0x10);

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
    std::unique_ptr<SavedOptions> options{};
    std::unique_ptr<KingdomsUi> interface_object{};
    std::unique_ptr<MainMenu> main_menu{};
    std::unique_ptr<BattleMenu> battle_menu{};
};

/// Calls opening the front end does not make itself.
///
/// An unset call ends the program and names the call. The front end owns
/// saved options, the image and sound forwards, interface binding, clearing
/// the entered flag, the dialogue and the menu file. Their declarations are
/// pending. Prepare, the desktop and the platform window belong to the
/// platform layer. The view size, the named movie, the movie player and the
/// logo are the video module. Network transport clears the network and
/// handles the skirmish choice. The definition loader scans the directory
/// and reads the unit files. The simulation sets the game speed. Effect
/// art and cursors are the screen runtime. The audio report is audio. Packet
/// fields and the lobby names are the network records. Status labels are the
/// console. Render info and the palette replace are the renderer. The three
/// definition loads are the definition tables. The palette key and path are
/// the file layer and the virtual file layer. Font reload, the bold face and
/// the text lock are the text module. Music is the music module. The cursor
/// token and the anchor are the heads-up display. The session is the online
/// service. The step mark, the scheduled step and the join report are the
/// runtime helper that stores them. The console open is the online console.
/// The lobby owns the battle menu and the direct join.
///
/// `create_options` and `create_ui` return the storage they were given.
/// `read_desktop` returns the size just read. `load_palette_file` returns
/// storage this routine releases after the font reload and the palette
/// replace. `schedule_step` receives `ui_boot_scheduled_step` and 0.
/// `lobby_names` returns 0 when no listed game is waiting. `explain_join`
/// returns 0 when the join failed. `construct_menu` is followed by the method
/// table, then `choose_skirmish`. Width and height passed to `load_bold` are
/// the desktop size.
struct FrontendBootHooks {
    void* context = nullptr;
    SavedOptions* (*create_options)(void* context, SavedOptions* storage) = nullptr;
    void (*prepare)(void* context) = nullptr;
    int32_t (*view_width)(void* context) = nullptr;
    int32_t (*view_height)(void* context) = nullptr;
    void (*clear_net)(void* context, int32_t value) = nullptr;
    void (*play_named)(void* context, int32_t value) = nullptr;
    void (*scan_base)(void* context, char* base_dir) = nullptr;
    /// Receives the fourth saved reference and snaps live speed to its target.
    void (*snap_speed)(void* context, oa_ref32 speed_options) = nullptr;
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
    /// Creates the interface with its image, font, text, input, cursor, sound and brush handlers.
    KingdomsUi* (*create_ui)(void* context, KingdomsUi* storage) = nullptr;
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
    void (*reload_fonts)(void* context, KingdomsUi* interface_object, uint8_t* file) = nullptr;
    void (*replace_palette)(void* context, uint8_t* file, int32_t origin, int32_t count) = nullptr;
    void* (*platform_object)(void* context) = nullptr;
    DesktopSize* (*read_desktop)(void* context, void* platform) = nullptr;
    void (*load_bold)(
        void* context,
        KingdomsUi* interface_object,
        int32_t left,
        int32_t top,
        int32_t width,
        int32_t height
    ) = nullptr;
    /// Sends the name prefix to the image handler.
    void (*forward_anims)(void* context, KingdomsUi* interface_object, const char* path) = nullptr;
    void* (*text_lock)(void* context) = nullptr;
    void (*bind_ui)(void* context, void* lock, KingdomsUi* interface_object) = nullptr;
    void (*load_cursors)(void* context) = nullptr;
    void (*load_music)(void* context) = nullptr;
    void (*platform_window)(void* context) = nullptr;
    void (*cursor_token)(void* context, uint32_t token) = nullptr;
    /// Stores the supplied reference as the interface sound handler's loader.
    void (*forward_sound_loader)(void* context, KingdomsUi* interface_object, uint32_t loader) =
        nullptr;
    /// Sends the name prefix to the sound handler.
    void (*forward_sounds)(void* context, KingdomsUi* interface_object, const char* path) = nullptr;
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
    /// Displays the join error and ends the process. Does not return to finish.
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

/// Identifies the startup step under a local name. In match modes 1, 2 and 3 the
/// callback opens the surrender dialog. Other modes release the cursor clip.
/// Only scheduling is implemented here. Invoking this stub ends the program.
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
/// Only returning paths call `finish`.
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

} // namespace oa::kingdoms::ui::frontend
