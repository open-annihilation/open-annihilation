// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch as the player meets it: the Library’s Games section and
// the OA buttons over the main menu and the F2 menus. Choose a game is the
// picker. Hit targets are at least 44 points. A button is drawn at the
// size the screen gives it. No window is opened. What the shell supplies,
// the Games rows and the buttons a menu wears are oa/ui/game_switch.
#pragma once

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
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

/// A key the screens move with.
using Key = kit::Key;

/// A pad button the screens move with. The same buttons Choose a game uses.
using PadButton = oa::ui::game_picker::PadButton;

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

/// Moves or activates with a key.
///
/// @param[in,out] screen the screen; its focus may move
/// @param key the key
/// @return what the key did
inline game_switch::Action press_key(game_switch::Screen& screen, Key key) {
    return oa::ui::game_picker::shared::press_key(screen, key);
}

/// Moves or activates with a pad button.
///
/// @param[in,out] screen the screen; its focus may move
/// @param button the button
/// @return what the button did
inline game_switch::Action press_pad(game_switch::Screen& screen, PadButton button) {
    return oa::ui::game_picker::shared::press_pad(screen, button);
}

/// Activates the control under a point, or nothing when the point misses.
///
/// @param[in,out] screen the screen; its focus moves to the control that was hit
/// @param x the point, in the screen's points
/// @param y the point, in the screen's points
/// @return what the control does
[[nodiscard]] game_switch::Action press_touch(game_switch::Screen& screen, int x, int y);

/// Reports whether every control's hit target is at least minimum_target.
///
/// @param screen the screen
/// @return true when every hit is large enough
inline bool targets_fit(const game_switch::Screen& screen) noexcept {
    return oa::ui::game_picker::shared::controls_fit(screen, game_switch::minimum_target);
}

/// Reads the settings in effect: the shell's, or the profile's without one.
///
/// @param hooks the shell's settings, if it supplies them
/// @param profile the player's preferences; null for none
/// @param inputs what a setting the profile does not hold falls back to
/// @return the settings
[[nodiscard]] engine_settings::EngineSettings active_settings(
    const game_switch::SwitchHooks& hooks,
    const std::filesystem::path* profile,
    const engine_settings::Inputs& inputs = {}
);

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
void draw_screen(
    const game_switch::Screen& screen, const kit::Canvas& canvas, const MarkIcons& icons = {}
);

/// The installed files the running game has found.
struct GameDetails {
    std::string folder{};
    std::string other{};
    bool gog{};
    bool expansion{};
};

/// Where the main menu shows on the canvas the dialogs are laid out on, for
/// the welcome tour over it.
struct TourPlace {
    kit::Rect menu{};          ///< the menu's picture, in the canvas's pixels
    kit::Point size{640, 480}; ///< the menu's natural size, in points
    /// The game runs in a window, whose title bar names it.
    bool windowed{};
    library::GameSlot game{library::GameSlot::kingdoms}; ///< the game whose menu it is
};

/// What the player answered in the welcome tour.
struct TourAnswer {
    /// Next left the online features step, with this choice.
    std::optional<bool> online{};
    bool finished{}; ///< Skip or Start playing ended the tour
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

    /// The graphics packs installed for the game, which the host lists each
    /// time Settings opens. Graphics shows a switch for each.
    struct GraphicsPacks {
        void* context{}; ///< given back to list
        /// Returns the packs installed for the game in play. Null lists none.
        std::vector<engine_settings::GraphicsPackRow> (*list)(void* context){};
    } graphics_packs{};

    /// Whether the performance statistics show, which the console can change
    /// for one run without storing it. Settings opens with that state, and
    /// OK stores it only when the player moved the row.
    struct FrameStats {
        void* context{}; ///< given back to shown
        /// Returns the state on screen. Empty, like a null function, is the
        /// stored setting.
        std::optional<bool> (*shown)(void* context){};
    } frame_stats{};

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
    bool handle(game_switch::Action action);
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

    /// Opens the welcome tour over the main menu, on its first step: online
    /// features, then the menu's OA buttons in their spotlight.
    ///
    /// It takes every key and pointer until Skip or Start playing.
    ///
    /// @param place where the menu shows
    /// @param online_on Turn on online features is chosen as it opens
    void open_tour(const TourPlace& place, bool online_on);

    /// Follows the menu to another place, as when the window is resized.
    ///
    /// @param place where the menu shows now
    /// @return true when the tour was laid out again
    bool place_tour(const TourPlace& place);

    /// Advances the pulse of the tour's Start playing.
    ///
    /// @param elapsed_ms the time since the last call, in milliseconds
    void tick_tour(uint32_t elapsed_ms);

    /// Returns the tour's step.
    ///
    /// @return the step on screen; nothing while the tour is closed
    [[nodiscard]] std::optional<first_run::Step> tour_step() const noexcept;

    /// Tells whether the tour shows the menu itself, with its buttons drawn
    /// (draw_marks) and its own dim around them.
    ///
    /// @return true on the tour's buttons step
    [[nodiscard]] bool tour_over_menu() const noexcept {
        return tour_step() == first_run::Step::buttons;
    }

    /// Consumes what the player answered in the tour since the last call.
    [[nodiscard]] TourAnswer take_tour_answer() noexcept;

    /// Consumes a request from Settings to show the tour again.
    [[nodiscard]] bool take_tour_request() noexcept;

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
    [[nodiscard]] bool modal() const noexcept {
        return model_ || settings_open_ || question_ || tour_;
    }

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
    [[nodiscard]] const game_switch::Screen& screen() const noexcept { return screen_; }

    /// Composes the open dialog, or the menu's marks, over the game's picture.
    /// The picture has the canvas's size under a dialog, and the menu's under the marks.
    ///
    /// @param context given back to pixel
    /// @param pixel takes a column, a row, the colour's red, green and blue,
    ///        and its alpha, by which a mark's soft edges and the tour's dim are
    ///        blended over the menu. It is 255 in any other dialog and never 0.
    void
    draw(void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t, uint8_t)) const;

    /// Composes the menu's marks alone, with none selected, whatever is open
    /// over them.
    ///
    /// @param context given back to pixel
    /// @param pixel as draw's
    void draw_marks(
        void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t, uint8_t)
    ) const;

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

    /// The open welcome tour.
    struct Tour {
        first_run::Session session{}; ///< its step and its controls
        first_run::Scene scene{};     ///< the step as it is laid out
        TourPlace place{};            ///< where the menu shows
        uint32_t waited_ms{};         ///< time since the pulse was last drawn
    };

    std::optional<Tour> tour_{};
    TourAnswer tour_answer_{};
    bool tour_request_{};
    /// Lays the tour's step out over the canvas, at the setup's own scale.
    void place_tour_step();
    /// Lays the tour's step out in the frame the canvas gave it.
    void lay_out_tour();
    /// Returns where a menu button is drawn, in the tour's points.
    ///
    /// @param id the button's id
    /// @return the square the button is drawn in; empty without the button
    [[nodiscard]] kit::Rect tour_button(std::string_view id) const;
    /// Does what the tour's player asked.
    ///
    /// @param outcome what a key or a pointer did
    /// @return true, as the tour owns every event
    bool take_tour(const first_run::Outcome& outcome);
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
    /// Writes where the open dialog lies, for the native window checks.
    void note_dialog() const;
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
    game_switch::Screen screen_{};
    game_switch::Screen menu_{};
    game_switch::OpenRequest request_{};
    std::unique_ptr<oa::platform::text_font::FontStack> fonts_{};
};

} // namespace oa::ui::settings
