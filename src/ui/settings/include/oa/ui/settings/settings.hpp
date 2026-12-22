// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch as the player meets it: the Library’s Games section and
// the OA buttons over the main menu and the F2 menus. Choose a game is the
// picker. Hit targets are at least 44 points. A button is drawn at the
// size the screen gives it. No window is opened.
#pragma once

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_picker/picker.hpp"
#include "oa/ui/game_picker/shared_input.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/library/uninstall.hpp"
#include "oa/ui/settings/profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::data::languages {
struct Language;
} // namespace oa::data::languages

namespace oa::ui::settings {

/// The settings the Kingdoms window uses when presenting the menu.
struct MenuDisplay {
    uint32_t frame_rate{60};                ///< frames a second
    engine_settings::MenuScaling scaling{}; ///< how the picture is scaled
    bool sync{true};                        ///< vertical sync
    bool native_density{true};              ///< the display's own pixels
    /// The window's frame stays while a battle is played. Menus always show it.
    bool framed{true};
    /// Interface size, as kit::layer_viewport takes it.
    int32_t interface_percent{kit::auto_with_fraction_percent};
};

/// The smallest hit target, in points.
inline constexpr int minimum_target = 44;

/// The game identified by a menu or by the Playing badge.
enum class GameShown : uint8_t { totala, kingdoms };

/// Kingdoms fills this. The shared settings screen does not include that game.
struct KingdomsLanguageHooks {
    /// The speech line for the language the running game is playing.
    /// The choice is the stored setting; the line names what is playing now.
    const char* (*speech)(const char* choice){};
};

/// Remembers the hooks. An empty hook leaves the shared screen on its own list.
void set_kingdoms_language_hooks(KingdomsLanguageHooks hooks);

/// The hooks Kingdoms registered, or empty.
[[nodiscard]] KingdomsLanguageHooks kingdoms_language_hooks();

/// The Mods rows Kingdoms publishes. Empty leaves the screen on No Mod alone.
/// The ids are the row's choices. OK stores folders[i] in the mod-folder
/// preference; it does not store the id.
struct KingdomsModChoices {
    std::span<const std::string_view> ids{};     ///< choice ids, No Mod first
    std::span<const std::string_view> names{};   ///< the names the rows show
    std::span<const std::string_view> details{}; ///< the line under each name
    std::span<const std::string_view> folders{}; ///< absolute folder; empty for No Mod
};

/// Remembers the Mods rows. Spans of different lengths are ignored.
void set_kingdoms_mod_choices(KingdomsModChoices choices);

/// The Mods rows Kingdoms published, or empty.
[[nodiscard]] KingdomsModChoices kingdoms_mod_choices();

class SettingsDialog;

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
    none,           ///< nothing
    cancel,         ///< leave without switching
    open_settings,  ///< show engine settings
    confirm_switch, ///< ask before starting Total Annihilation
    open_library,   ///< show the Library on Games
};

/// A key the screens move with.
using Key = kit::Key;

/// A pad button the screens move with. The same buttons Choose a game uses.
using PadButton = oa::ui::game_picker::PadButton;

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
    std::array<Control, 3> controls{}; ///< the first choice or the menu's OA buttons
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
    /// True for a folder discovered by the shell on this start.
    bool found_folder{};
    /// The active profile for one-time notices, valid until the game closes.
    const std::filesystem::path* profile{};
    /// The folder for the player's Kingdoms files, supplied by the shell.
    const std::filesystem::path* files{};

    /// The other installation, when it can be opened from Games.
    const std::filesystem::path* ta_folder{};

    /// Checks the current restrictions before offering or accepting a switch.
    [[nodiscard]] SwitchRefusal may_switch(GameShown target) const noexcept;
};

/// A first launch can go directly to the one discovered game. A picker,
/// explicit game, folder or remembered choice takes precedence.
struct Discovery {
    bool interactive{};
    bool forced{};
    bool remembered{};
    bool explicit_folder{};
    bool has_ta{};
    bool found_kingdoms{};
    /// True when the one discovered game can start without the picker.
    [[nodiscard]] bool start_kingdoms() const noexcept;
};

/// Opens the OA buttons laid over a menu.
///
/// `mainmenu` and `mainmenu1` are Kingdoms' main menu. `oa_ta_main_menu` is
/// Total Annihilation's. The three F2 menus and the playback menu
/// (`oa_f2menu_replay`) offer Settings only, at the panel's bottom left
/// across from Resume. The game switch is there when both games are
/// installed, and not during a match.
///
/// @param menu the screen's name
/// @param request which game is playing, and whether both are installed
/// @return the screen
[[nodiscard]] Screen open_menu(const char* menu, const OpenRequest& request);

/// Moves or activates with a key.
///
/// @param[in,out] screen the screen; its focus may move
/// @param key the key
/// @return what the key did
inline Action press_key(Screen& screen, Key key) {
    return oa::ui::game_picker::shared::press_key(screen, key);
}

/// Moves or activates with a pad button.
///
/// @param[in,out] screen the screen; its focus may move
/// @param button the button
/// @return what the button did
inline Action press_pad(Screen& screen, PadButton button) {
    return oa::ui::game_picker::shared::press_pad(screen, button);
}

/// Activates the control under a point, or nothing when the point misses.
///
/// @param[in,out] screen the screen; its focus moves to the control that was hit
/// @param x the point, in the screen's points
/// @param y the point, in the screen's points
/// @return what the control does
[[nodiscard]] Action press_touch(Screen& screen, int x, int y);

/// Reports whether every control's hit target is at least minimum_target.
///
/// @param screen the screen
/// @return true when every hit is large enough
inline bool targets_fit(const Screen& screen) noexcept {
    return oa::ui::game_picker::shared::controls_fit(screen, minimum_target);
}

/// What a Library package action did for the menu.
struct PackageActionResult {
    /// True when the Library should be read again.
    bool reload{false};
    /// Set when Uninstall removed nothing, and why. Empty when it was not an uninstall.
    std::optional<library::UninstallProblem> problem{};
    /// Set when Uninstall was refused because the package is in use.
    std::optional<library::UninstallStep> blocked{};
};

/// What the shell supplies for the duration of one game.
struct SwitchHooks {
    OpenRequest request{};
    void* context{};
    /// Reads the games and advances any installation. Null uses the two known menus.
    library::Games (*read)(void*){};
    /// Handles a row action. True asks the shell to change games. Null does nothing.
    bool (*press)(void*, library::GameSlot){};
    /// Requested size for the window and dialogs. Zero keeps the menu's size.
    kit::Point viewport{};
    /// The game's window remembers its size and place for the next start of
    /// either game. False for a run nobody watches, and for one whose
    /// command line names the size, a window or full screen.
    bool remember_window{};
    /// Chooses and stores a usable folder. An empty result cancels or gives a problem.
    /// A new folder for the running game requests a fresh start from the shell.
    std::string (*choose_folder)(void*, GameShown, std::string& problem){};
    /// Current settings for the active game. Null keeps settings in this dialog only.
    const ProfileSettings* settings{};
    /// The operating system's language, which System default names. Null names English.
    const oa::data::languages::Language* system_language{};
    /// Applies accepted changes, the interface language among them. Null
    /// leaves them local to the dialog.
    void (*accept_settings)(void*, const engine_settings::EngineSettings&, bool restored){};
    /// Connects the active game's preferences to this profile.
    void (*bind_options)(void*, GameOptions){};
    /// True once the game has supplied its options.
    bool game_controls{};
    /// Fills the Library's installed packages and map packs. Null keeps Games only.
    void (*read_packages)(void*, library::Inputs&){};
    /// Handles a package action. Play now and Switch off run at once.
    /// Uninstall runs only after the question's Uninstall button: the menu
    /// asks first. `reload` asks the Library to be read again.
    PackageActionResult (*act_on_package)(
        void*, library::Action, const library::Library&, const library::EntryId&
    ){};
};

/// Binds the current menu to the shell. An empty table detaches it.
void set_switch_hooks(const SwitchHooks& hooks) noexcept;

/// Supplies the active game's options for the current session.
/// @param options game-specific preference readers and writers
void bind_game_options(GameOptions options);

/// The current game's settings and folder availability.
[[nodiscard]] OpenRequest current_request() noexcept;

/// Returns the settings in effect: the shell's, or the profile's without one.
///
/// @param inputs what a missing setting falls back to, the game's unit limits
///     among them. The shell's settings were read with the same.
/// @return the settings
[[nodiscard]] engine_settings::EngineSettings
current_settings(const engine_settings::Inputs& inputs);

/// What the shell asks of the game's window.
struct WindowChoice {
    /// The size --resolution names for this run; zero for none.
    kit::Point resolution{};
    /// The Screen size both games share; Desktop while none is stored.
    engine_settings::ScreenSize stored{};
    /// SwitchHooks::remember_window.
    bool remember{};
};

/// Returns what the shell asks of the running game's window.
///
/// @return the size of this run, the size stored and whether the window's
///     place is remembered
[[nodiscard]] WindowChoice window_choice();

/// Stores the Screen size the player chose for both games, as OK in Settings
/// does (SwitchHooks::accept_settings). Without a shell nothing is stored.
///
/// @param size the size; desktop_screen_size for Desktop
void choose_screen_size(engine_settings::ScreenSize size);

/// Returns the Library rows, including the latest download progress.
[[nodiscard]] library::Games current_games();

/// Gives an enabled row to the shell. True ends the current game.
[[nodiscard]] bool press_game(library::GameSlot game, bool in_match, const library::Games& games);

/// The shipped pictures the Library and Settings buttons draw, which the
/// host keeps.
struct MarkIcons {
    void* context{};
    /// Returns the Library button's picture, or the Settings button's, for a
    /// button of a side in pixels. An empty picture, like a null function,
    /// draws the OA mark.
    oa::ui::frontend_renderer::RgbaPicture (*read)(void* context, bool library, int32_t side){};
};

/// Draws the button that starts the other game, as both main menus show it:
/// a disc in the accent with the game's short name.
///
/// @param canvas where it is drawn
/// @param face the button, in the canvas's points
/// @param state how it looks
/// @param name the other game's short name; empty leaves the disc bare
void draw_game_switch(
    const kit::Canvas& canvas,
    const kit::Rect& face,
    kit::OaButtonState state,
    std::string_view name
);

/// Draws the picker or menu in the host's 640 by 480 canvas.
///
/// @param screen the picker or the menu's buttons
/// @param canvas the host's canvas
/// @param icons the pictures of the Library and Settings buttons
void draw_screen(const Screen& screen, const kit::Canvas& canvas, const MarkIcons& icons = {});

/// The installed files the running game has found.
struct GameDetails {
    std::string folder{};
    std::string other{};
    bool gog{};
    bool expansion{};
};

/// The controls on a game's menu and the modal screens above it.
/// An input method returns true when the overlay consumed the event.
class Overlay {
  public:

    /// Creates a closed menu.
    Overlay();
    /// Releases the menu and its dialogs.
    ~Overlay();
    /// Attaches to a main menu or a pause menu.
    ///
    /// @param name the menu resource name
    /// @param size the menu's natural size in points
    /// @param shift movement of the menu from its installed position
    void open_menu(const char* name, kit::Point size = {640, 480}, kit::Point shift = {});
    /// Lays the dialogs out on a window from now on, in its own pixels.
    ///
    /// Until it is called they are laid out on the menu's requested size.
    ///
    /// @param window the window's pixels, density and safe insets; its scale is not read
    void place_in(const kit::Viewport& window);

    /// The pictures of the Library and Settings buttons, which the host sets.
    MarkIcons icons{};

    /// Installed game details for the Games page, kept between visits.
    GameDetails details{};

    /// What the host says of the game's window, which Settings' Graphics
    /// page shows the next time it opens.
    struct GameWindow {
        /// The sizes the display offers, narrower first. Empty keeps the
        /// dialog's own list.
        std::vector<engine_settings::ScreenSize> offered{};
        /// The window's own size. Empty in full screen and without a window.
        std::optional<engine_settings::ScreenSize> size{};
    } window{};

    /// What Settings says of the renderer, kept up to date by the host.
    engine_settings::AccelerationStatus acceleration{};

    /// The input devices this run has used. Settings lists Touch and
    /// Controller for them.
    struct Devices {
        bool touch{}; ///< a finger has touched the screen
        bool pad{};   ///< a controller has sent input
    } devices{};

    /// Opens Settings from the application shortcut when no dialog is open.
    bool open_settings();
    /// Shows a menu notice. The id must live as long as this menu.
    /// An optional second button asks the host to show the installation folder.
    void notice(const char* id, std::string title, std::string body, bool offer_folder = false);
    /// Consumes a request from the folder button of a notice.
    [[nodiscard]] bool take_folder_request() noexcept;

    /// Consumes a request to open the Atlas of Darien.
    [[nodiscard]] bool take_atlas_request() noexcept;

    /// Consumes a request to open the key bindings page. Settings stays closed.
    [[nodiscard]] bool take_key_bindings_request() noexcept;

    /// Consumes a Screen size the player moved to in Settings, accepted
    /// with OK, also where it is the size stored already.
    ///
    /// @return the size, already stored; empty when it was not moved
    [[nodiscard]] std::optional<engine_settings::ScreenSize> take_screen_size() noexcept;

    /// Consumes a change of the interface language, accepted with OK.
    [[nodiscard]] bool take_language_change() noexcept;

    /// Whether Games asked for the other game's installation.
    bool other_folder() const noexcept { return other_folder_; }

    /// A requested folder among the player's own files, empty for the installation.
    std::string_view folder_name() const noexcept { return folder_name_; }

    /// Returns the focused control's text for the menu's help line.
    ///
    /// @param fallback the help caption under the pointer
    /// @return the focused mark’s caption or the original menu caption
    [[nodiscard]] std::string help_text(const std::string& fallback = {}) const;
    /// Opens or closes a dialog, or asks the shell to change games.
    bool handle(Action action);
    /// Routes a keyboard press.
    bool key(Key key);
    /// Routes a pad press.
    bool pad(PadButton button);
    /// Moves the pointer highlight and reports whether it changed.
    ///
    /// The marks are placed in menu points. While a dialog is open (dialog_open),
    /// this and the pointer methods below take the canvas's pixels.
    bool hover(int x, int y);
    /// Routes a click or a tap.
    bool touch(int x, int y);

    /// Scrolls Settings or the Library under the pointer.
    /// @param x pointer column in the canvas's pixels
    /// @param y pointer row in the canvas's pixels
    /// @param notches wheel travel, positive towards the top
    /// @return whether the overlay handled the turn
    bool wheel(int x, int y, float notches);

    /// Opens Settings from its keyboard shortcut.
    ///
    /// @return true if the menu offers Settings and no modal dialog is open
    bool settings_shortcut();

    /// Releases a pointer over a menu mark or a modal dialog.
    bool release(int x, int y);

    /// Delivers the accepted settings once to the active game.
    /// @return the choices until the next edit, or null if there is no change to apply
    [[nodiscard]] const engine_settings::EngineSettings* take_game_settings() noexcept;

    /// Updates installation progress and returns whether the screen changed.
    bool update();

    /// Returns the size requested for the window, in points.
    [[nodiscard]] kit::Point viewport() const noexcept { return viewport_; }

    /// Returns where the open dialog lies on the canvas, in its pixels.
    [[nodiscard]] const kit::Rect& place() const noexcept { return place_; }

    /// Returns a number that changes whenever the open dialog's picture does.
    [[nodiscard]] uint64_t revision() const noexcept { return revision_; }

    /// Returns the visible controls for reading and automation.
    [[nodiscard]] const kit::DisplayList& controls() const noexcept { return list_; }

    /// True while the game below must not handle input.
    [[nodiscard]] bool modal() const noexcept { return model_ || settings_open_ || question_; }

    /// True while a dialog or a notice shows, rather than the menu's marks alone.
    [[nodiscard]] bool dialog_open() const noexcept { return modal() || iron_notice_; }

    /// Whether Escape with nothing selected opens the pause menu.
    bool escape_opens_menu() const;

    /// Current window choices, updated on OK.
    [[nodiscard]] const MenuDisplay& display() const noexcept { return display_; }

    /// Longest wait for an event before presenting the next frame.
    [[nodiscard]] uint32_t frame_wait_ms() const noexcept { return 1000 / display_.frame_rate; }

    /// True when the shell should finish this game.
    [[nodiscard]] bool switching() const noexcept { return switching_; }

    /// The screen taking input.
    [[nodiscard]] const Screen& screen() const noexcept { return screen_; }

    /// Composes the open dialog, or the menu's marks, over the game's picture.
    /// The picture has the canvas's size under a dialog, and the menu's under the marks.
    ///
    /// @param context given back to pixel
    /// @param pixel takes a column, a row, the colour's red, green and blue,
    ///        and its alpha, by which a mark's soft edges are blended over the
    ///        menu. It is 255 in a dialog and never 0.
    void
    draw(void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t, uint8_t)) const;

    /// Draws the open dialog alone, at the canvas's pixels and the player's
    /// interface size.
    ///
    /// @return a picture of place's size
    [[nodiscard]] paint::Canvas draw_dialog() const;

    /// Tells the player, once, that this folder has no Iron Plague data.
    void show_iron_plague_notice();

    /// True when the notice's focus ring is shown.
    [[nodiscard]] bool notice_focus_shown() const noexcept {
        return iron_notice_ && iron_notice_->focus_shown;
    }

    /// True when the pointer is over one of the notice's buttons.
    [[nodiscard]] bool notice_button_hovered() const noexcept {
        return iron_notice_ && iron_notice_->hovered != kit::no_control;
    }

  private:

    std::unique_ptr<SettingsDialog> settings_{};
    MenuDisplay display_{};
    bool settings_open_{};
    std::unique_ptr<kit::Question> question_{};
    int question_height_{};
    bool folder_request_{};
    bool atlas_request_{};
    bool key_bindings_request_{};
    bool language_changed_{};
    bool other_folder_{};
    std::string_view folder_name_{};
    bool notice_{};
    /// The question or notice belongs to the Library, which stays open under it.
    bool library_prompt_{};
    /// The entry the Uninstall question is asking about.
    std::optional<library::EntryId> pending_uninstall_{};
    /// Shows a question or a notice over the Library.
    void show_library_question(kit::Question asked, bool as_notice);
    /// Asks before uninstall, or shows why the package is in use.
    ///
    /// @param entry the entry
    /// @return true when a question or a notice is showing
    bool begin_uninstall(const library::EntryId& entry);
    /// Removes the package once the question's Uninstall button is pressed.
    void apply_uninstall(const library::EntryId& entry);
    /// Takes the answer to an uninstall question or its notice.
    bool answer_library_prompt(kit::QuestionAnswer answer);
    /// Reads the canvas and the scale the interface size gives on it.
    void measure();
    /// Centres the open dialog in the canvas's safe area.
    ///
    /// @param size the dialog's size, in points
    void centre(kit::Point size);
    /// Lays the open dialog out again, whichever it is.
    void lay_out_dialog();
    /// Centres Settings and builds its controls.
    void place_settings();
    /// Centres the active prompt and builds its controls.
    void place_prompt();
    /// Centres the Iron Plague notice and builds its controls.
    void place_iron_notice();
    kit::Fonts question_fonts_{};
    std::unique_ptr<kit::Notice> iron_notice_{};
    int notice_height_{};
    /// Closes the notice on OK, Enter or Escape and leaves the menu underneath.
    bool take_notice(kit::NoticeAction action);
    /// Restores the menu and its accessible controls.
    void show_menu();
    /// Counts the player's packages on the main menu's Library button, as
    /// Total Annihilation's button does. Without the packages it wears nothing.
    ///
    /// @param inputs the Library's inputs, its packages read
    void count_packages(const library::Inputs& inputs);
    /// Reads the games, and the packages when the shell supplies them.
    ///
    /// @return the Library's inputs
    [[nodiscard]] library::Inputs read_library() const;
    /// Takes the answer to the switch prompt.
    ///
    /// @param answer the selected button or focus change
    /// @return true while the prompt owns the event
    bool answer(kit::QuestionAnswer answer);
    /// Refreshes the dialog or restores the main menu.
    ///
    /// @param close whether the player accepted or cancelled
    /// @return true while Settings owns the event
    bool refresh_settings(bool close);
    kit::Point viewport_{640, 480};
    /// The window the dialogs are laid out on; none before the first place_in.
    std::optional<kit::Viewport> window_{};
    /// What the dialogs are laid out on, at the scale they are drawn at.
    kit::Viewport canvas_{};
    /// The room the canvas leaves them, in points.
    kit::Frame room_{};
    kit::Rect place_{};
    uint64_t revision_{};
    std::unique_ptr<library::Library> model_{};
    library::ScreenState state_{};
    kit::DisplayList list_{};
    /// Centres the Library and builds its controls.
    void layout();
    /// Reads the games, and the packages when the shell supplies them, then lays the Library out.
    ///
    /// @param focus_search true when the search field takes the focus
    void load_packages(bool focus_search);
    /// Handles a Games action or a request to close the Library.
    bool take(const library::ScreenResult& result);
    /// Maps a pixel of the canvas to the open dialog's own points.
    [[nodiscard]] kit::Point dialog_point(int x, int y) const noexcept;
    /// Routes a pointer in the canvas's pixels.
    bool pointer(library::PointerKind kind, int x, int y);
    bool switching_{};
    Screen screen_{};
    Screen menu_{};
    OpenRequest request_{};
    std::unique_ptr<oa::platform::text_font::FontStack> fonts_{};
};

} // namespace oa::ui::settings
