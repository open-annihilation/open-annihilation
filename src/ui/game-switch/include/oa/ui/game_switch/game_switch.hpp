// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch between the shell and the running game: what the shell
// supplies for one game (SwitchHooks), the Library's Games rows and a press
// on one, and the OA buttons a menu wears. It draws nothing and links no
// SDL, so a build without the platform layer answers the same.
#pragma once

#include "oa/ui/engine_settings.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/uninstall.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <optional>
#include <string>
#include <string_view>

namespace oa::data::languages {
struct Language;
} // namespace oa::data::languages

namespace oa::ui::engine_settings {
enum class DialogAction : uint8_t;
struct Dialog;
struct GameContentStray;
} // namespace oa::ui::engine_settings

namespace oa::ui::library {
struct LibraryPlace;
} // namespace oa::ui::library

namespace oa::ui::oa_layer {
class OaLayer;
} // namespace oa::ui::oa_layer

namespace oa::ui::settings {
struct GameOptions;
struct ProfileSettings;
} // namespace oa::ui::settings

namespace oa::ui::game_switch {

/// The smallest hit target, in points.
inline constexpr int minimum_target = 44;

/// The game identified by a menu or by the Playing badge.
enum class GameShown : uint8_t { totala, kingdoms };

/// Why a switch is refused. `none` means it may go ahead.
enum class SwitchRefusal : uint8_t {
    none,            ///< the switch may go ahead
    during_match,    ///< a match is running; the main menu can switch
    command_line,    ///< the command line named this run's game
    missing_install, ///< the other game's folder is not set
    already_there,   ///< that game is already the one running
};

/// What a control does when it is chosen.
enum class Action : uint8_t {
    none,          ///< nothing
    cancel,        ///< leave without switching
    open_settings, ///< show engine settings
    open_library,  ///< show the Library on Games
};

/// One control the player can reach.
struct Control {
    const char* id{};        ///< a stable name
    int x{};                 ///< hit left, in points
    int y{};                 ///< hit top, in points
    int width{};             ///< hit width, in points
    int height{};            ///< hit height, in points
    int drawn_width{};       ///< the mark's width; 0 when the hit is the mark
    int drawn_height{};      ///< the mark's height; 0 when the hit is the mark
    const char* label_key{}; ///< the English words, as the language file keys them
    Action action{Action::none};
};

/// One screen of the switch.
struct Screen {
    const char* id{};                  ///< the screen's name on the flow map
    kit::ToneSet tone{};               ///< the tone set the screen draws with
    const char* title{};               ///< the English title, or null
    const char* locked{};              ///< why a switch is refused, or null
    const char* exit_caption{};        ///< the Exit caption, or null
    std::array<Control, 2> controls{}; ///< the menu's OA buttons
    bool kingdoms_main_menu{};         ///< the marks share the menu's help line
    kit::OaButtonMark library_mark{};  ///< what the Library button wears
    int control_count{0};
    bool mark_held{}; ///< the pointer pressed the pause menu's mark
    int focus{0};     ///< the control keys and the pad act on
};

/// What the player has installed, and whether a switch is locked.
struct OpenRequest {
    bool both_installed{false};     ///< both games have a usable folder
    bool during_match{false};       ///< a match is running
    bool command_line_chose{false}; ///< `--game` named this run
    bool phone{false};              ///< an iPhone or an iPad, whose missing folder says Set up
    GameShown playing{GameShown::totala};
    /// Where the shell discovered the folder on this start, in the words of
    /// oa::platform::game_installs::source_words; empty for a folder it did
    /// not discover. Valid until the game closes.
    std::string_view found_from{};
    /// The active profile for one-time notices, valid until the game closes.
    const std::filesystem::path* profile{};
    /// The folder for the player's Kingdoms files, supplied by the shell.
    const std::filesystem::path* files{};

    /// Total Annihilation's folder, for a game whose menus show and open it;
    /// null for one whose menus do not. Valid until the game closes.
    const std::filesystem::path* ta_folder{};

    /// Checks the current restrictions before offering or accepting a switch.
    [[nodiscard]] SwitchRefusal may_switch(GameShown target) const noexcept;
};

/// Tells whether a menu is one of the pause menus, the playback menu of a
/// recording among them. All four are drawn on the same installed panel.
///
/// @param menu the screen's name
/// @return true for a pause menu
[[nodiscard]] bool f2_menu(std::string_view menu) noexcept;

/// Opens the OA buttons laid over a menu.
///
/// `mainmenu` and `mainmenu1`, Kingdoms' main menu, offer the Library and
/// Settings. The three F2 menus and the playback menu (`oa_f2menu_replay`)
/// offer Settings only, at the panel's bottom left across from Resume. Any
/// other menu offers none.
///
/// @param menu the screen's name
/// @return the screen
[[nodiscard]] Screen open_menu(const char* menu);

/// What a Library package action did for the menu.
struct PackageActionResult {
    /// True when the Library should be read again.
    bool reload{false};
    /// Uninstall waits for files another program holds, and
    /// SwitchHooks::end_package_action says later what it did.
    bool waiting{false};
    /// Set when Uninstall removed nothing, and why. Empty when it was not an uninstall.
    std::optional<library::UninstallProblem> problem{};
    /// Set when Uninstall was refused because the package is in use.
    std::optional<library::UninstallStep> blocked{};
};

/// What the command line asks of the pixel density of the game's window. The
/// shell reads it once, and both games decide their window's density from it.
struct WindowDensity {
    /// The Hardware acceleration level a flag names; empty for no flag.
    std::optional<engine_settings::HardwareAcceleration> flag{};
    /// This platform's windows open at the display's own pixel density.
    bool platform_native{};
    bool asked{};      ///< --native-density
    bool unattended{}; ///< a check, a benchmark or another scripted run
    bool capture{};    ///< the run captures video
};

/// Identifies the first file preventing online play.
struct GameFileProblem {
    std::string file{};             ///< empty when the files passed
    std::filesystem::path folder{}; ///< folder holding the file
    bool stray{};                   ///< Remove… can take the archive away
    bool external{};                ///< the installation is outside the managed copy
    std::string sentence{};         ///< the reason in the player's language
};

/// What an expansion asks of a check on the way in: of the game's files, or
/// of the game's update centre.
enum class EntryAction : uint8_t {
    check,  ///< start the check, including on Try again
    poll,   ///< read the answer or follow a download
    update, ///< take the update centre's offer
    cancel, ///< stop waiting or discard the download
};

struct UpdateScene;

/// The game's copied files, for a game that leaves them to the shell: Settings'
/// Game Content, the main menu's notice about them and the check before online
/// play. Every function takes `context` back first. They are set together.
struct GameContentHooks {
    void* context{}; ///< passed back to every member
    /// Lists the game's bundles in a dialog about to open, and starts their check.
    void (*fill)(void* context, engine_settings::Dialog& dialog){};
    /// Brings the rows up to date, and tells whether they show something else.
    bool (*refresh)(void* context, engine_settings::Dialog& dialog){};
    /// Does what Check again, Copy again from… or a copy's Cancel asks.
    void (*take)(
        void* context, engine_settings::Dialog& dialog, engine_settings::DialogAction action
    ){};
    /// Returns the question Remove… asks before a stray archive goes. Its
    /// primary button removes it.
    kit::Question (*ask_stray)(void* context, const engine_settings::GameContentStray& stray){};
    /// Removes a stray archive and checks the copy again. The dialog is null
    /// once it has closed.
    void (*remove_stray)(
        void* context,
        engine_settings::Dialog* dialog,
        const engine_settings::GameContentStray& stray
    ){};
    /// Stops a check and a copy and waits for both, as the dialog closes.
    void (*finish)(void* context){};
    /// Checks the installation in play. Quiet runs check the managed copy
    /// alone. Null when the shell provides no file check.
    GameFileProblem (*entry_files)(
        void* context, const std::filesystem::path& folder, bool quiet
    ){};
    /// The same check on a thread of its own, for a player who can cancel it.
    /// Returns nothing until the answer is there.
    std::optional<GameFileProblem> (*follow_entry_files)(
        void* context, const std::filesystem::path& folder, EntryAction action
    ){};
    /// Follows the check of the installation in play that a start makes, and
    /// tells the player over the main menu when its files differ. The game
    /// calls it once a frame.
    void (*follow_start)(
        void* context, const std::filesystem::path& folder, const UpdateScene& scene
    ){};
};

/// Where a game stands this frame, for the shell's windows about a new
/// release and the game's files: they show on the game's own layer, over its main menu.
struct UpdateScene {
    oa_layer::OaLayer* layer{}; ///< the game's layer; null before it has one
    uint16_t main_menu{};       ///< the layer's id of the game's main menu
    bool at_menu{};             ///< the main menu is up, whatever is open over it
    bool settled{};             ///< the main menu shows with nothing over it
    bool in_match{};            ///< a battle is played
    bool opens_pages{};         ///< open_page can show a page in a browser
    void* game{};               ///< what both functions are called with
    /// Shows a page in the browser.
    void (*open_page)(void* game, const std::string& address){};
    /// Shows a folder in the system's file manager.
    void (*open_folder)(void* game, const std::filesystem::path& folder){};
};

/// How far the update has taken the entry.
enum class EntryResult : uint8_t {
    waiting,         ///< waiting for the feed
    current,         ///< the game can go on
    offer,           ///< Update or Cancel
    failed,          ///< Try again or Cancel
    downloading,     ///< the player can still cancel
    download_failed, ///< tell the player why and stay out
    page,            ///< the release's page opened
    restarting,      ///< install and start again
    cancelled,       ///< stay on the menu
};

/// The update centre's answer for an expansion's own questions.
struct EntryUpdate {
    EntryResult result{};
    std::string text{};  ///< offered version, progress line or download failure
    int32_t percent{-1}; ///< whole percent, or -1 when unknown
};

/// A new release, from the check to the install and the way back, for a game
/// that leaves it to the shell. Without functions nothing is checked.
struct UpdateHooks {
    void* context{}; ///< what every function is called with
    /// Fills Updates. True when it shows something else than before.
    bool (*paint)(void* context, engine_settings::Dialog& dialog){};
    /// Does what a button of Updates asks.
    void (*take)(
        void* context, engine_settings::Dialog& dialog, engine_settings::DialogAction action
    ){};
    /// Follows the check and the channel OK stored.
    void (*keep)(void* context, const engine_settings::Dialog& dialog){};
    /// Each frame: checks, downloads, and shows its windows on the game's
    /// layer. True asks the game to close, for an install or the way back.
    bool (*tick)(void* context, const UpdateScene& scene){};
    /// Returns what Settings' and the Library's headers add to the version,
    /// such as "9.9.9 · 41%"; empty for nothing.
    std::string (*note)(void* context){};
    /// Puts the keys' focus on the main menu's update pill, or takes it off.
    /// False when no pill shows.
    bool (*focus_pill)(void* context, bool on){};
    /// Opens the update centre, as a press on the pill does.
    void (*press_pill)(void* context){};
    /// Drives a check the game asks about itself. Null cannot check.
    EntryUpdate (*entry)(void* context, EntryAction action){};
};

/// What the shell supplies for the duration of one game.
struct SwitchHooks {
    OpenRequest request{};
    void* context{};
    /// Reads the games and advances any installation. Null uses the two known menus.
    library::Games (*read)(void*){};
    /// Returns the folder a row's game is installed in, which the Library
    /// calls Installed; empty while it is not. Null knows of none.
    std::filesystem::path (*installed)(void*, library::GameSlot){};
    /// Handles a row action. True asks the shell to change games. Null does nothing.
    bool (*press)(void*, library::GameSlot){};
    /// Requested size for the window and dialogs. Zero keeps the menu's size.
    kit::Point viewport{};
    /// The game's window remembers its size and place for the next start of
    /// either game. False for a run nobody watches, and for one whose
    /// command line names the size, a window or full screen.
    bool remember_window{};
    /// What the command line asks of the window's pixel density.
    WindowDensity density{};
    /// Chooses and stores a usable folder. An empty result cancels or gives a problem.
    /// A new folder for the running game requests a fresh start from the shell.
    std::string (*choose_folder)(void*, GameShown, std::string& problem){};
    /// Current settings for the active game. Null keeps settings in this dialog only.
    const oa::ui::settings::ProfileSettings* settings{};
    /// The operating system's language, which System default names. Null names English.
    const oa::data::languages::Language* system_language{};
    /// Tells whether the setup before the game has asked for the language on
    /// this start, so that the game's welcome goes on after that step. Null:
    /// it has not.
    bool (*language_asked)(){};
    /// Applies accepted changes, the interface language among them. Null
    /// leaves them local to the dialog.
    void (*accept_settings)(void*, const engine_settings::EngineSettings&, bool restored){};
    /// Shows the shared words in a language a player has just chosen, before
    /// OK keeps it: "system" or a tag. Null leaves them until accept_settings.
    void (*show_language)(void*, std::string_view choice){};
    /// Reads the shared words again with those of the installed language packs.
    /// A folder's words replace those of the ones before it. Null leaves the
    /// packs' words out.
    void (*show_pack_words)(void*, std::span<const std::filesystem::path> folders){};
    /// Tells, once, that the setup which ran before the game was loaded set
    /// this game up on this start, so its welcome counts on from there. Null
    /// is no.
    bool (*setup_continues)(){};
    /// Tells whether that setup ended with a key, so the welcome opens with
    /// its focus ring. Null is no.
    bool (*setup_by_keys)(){};
    /// Settings' Game Content. Without functions the page lists no files.
    GameContentHooks game_content{};
    /// A new release: its check, Settings' Updates, the download and the install.
    UpdateHooks updates{};
    /// Connects the active game's preferences to this profile.
    void (*bind_options)(void*, oa::ui::settings::GameOptions){};
    /// True once the game has supplied its options.
    bool game_controls{};
    /// Starts the same game again with the newly stored mod choice. Null
    /// when a change cannot take effect during this run.
    void (*restart)(void*, const std::filesystem::path& folder){};
    /// The player's place across a restart from the Library. The shell keeps
    /// it until the next run takes it. Null when the game handles its own restart.
    std::optional<library::LibraryPlace>* library_return{};
    /// The saved game to resume once after a change of mod. Null without a restart.
    std::filesystem::path* pending_load{};
    /// Handles a package action. Play now and Switch off run at once.
    /// Uninstall runs only after the question's Uninstall button: the menu
    /// asks first. `reload` asks the Library to be read again.
    PackageActionResult (*act_on_package)(
        void*, library::Action, const library::Library&, const library::EntryId&
    ){};
    /// Returns what an action that waited did, still `waiting` until it has
    /// ended. The menu asks once a frame. Null when no action ever waits.
    PackageActionResult (*end_package_action)(void*){};
};

/// Binds the current menu to the shell. An empty table detaches it.
void set_switch_hooks(const SwitchHooks& hooks) noexcept;

/// Returns what the shell bound, for the settings glue and the menu's host
/// to read and to note what the game has since supplied.
///
/// @return the table set_switch_hooks was given last; empty before the first
[[nodiscard]] SwitchHooks& switch_hooks() noexcept;

/// The current game's settings and folder availability.
[[nodiscard]] OpenRequest current_request() noexcept;

/// Returns the Library rows, including the latest download progress.
[[nodiscard]] library::Games current_games();

/// Gives an enabled row to the shell. True ends the current game.
[[nodiscard]] bool press_game(library::GameSlot game, bool in_match, const library::Games& games);

} // namespace oa::ui::game_switch
