// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Open Annihilation's own screens over Kingdoms: Settings, the Library,
// notices and questions. The OA layer (src/ui/oa-layer) hosts them for both
// games. Kingdoms hands it what it knows (oa::app::GameSurface), its window
// and its settings' store, and gives it input and a place in the picture.
// A build without the platform layer has no OA layer: its menus still have
// their buttons' places, and nothing opens over them.
#pragma once

#include "menu_marks.hpp"

#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/platform/screen_reader.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/pad_controls.hpp"
#include "oa/ui/settings/settings.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
struct AutomationControl;
struct ModStartGaps;
} // namespace oa::app

namespace oa::ui::kit {
struct Question;
} // namespace oa::ui::kit

namespace oa::ui::oa_layer {
class OaLayer;
struct SetupPointed;
} // namespace oa::ui::oa_layer

namespace oa::kingdoms::app {

class LanRoom;
struct Runtime;
struct WatchedPlace;

/// Shows and stores a language chosen in the Library or the welcome tour.
///
/// @param[in,out] runtime the running game
/// @param tag the language's tag
void apply_language(Runtime& runtime, const std::string& tag);

/// Works the open screens by their controls' names, for the tests.
struct OaScreensProbe;

/// What the player answered in the welcome tour.
struct TourAnswer {
    /// The language chosen, as its tag.
    std::optional<std::string> language{};
    /// Next left the online features step, with this choice.
    std::optional<bool> online{};
    bool finished{}; ///< Skip or Start playing ended the tour
    bool again{};    ///< Settings' SHOW AGAIN was accepted with OK
};

/// Open Annihilation's screens over a run of Kingdoms.
class OaScreens {
  public:

    /// Makes the screens of a run, with none open.
    ///
    /// @param runtime the run, which outlives them
    explicit OaScreens(Runtime& runtime);
    OaScreens(const OaScreens&) = delete;
    OaScreens& operator=(const OaScreens&) = delete;

    /// Closes every screen.
    ~OaScreens();

    /// The buttons of the menu on screen.
    MenuMarks marks{};

    /// What Settings' Games page says of the installation.
    oa::ui::settings::GameDetails details{};

    // -- The menu under them -------------------------------------------------

    /// Follows a menu that opened: its buttons, and the settings in effect.
    ///
    /// @param menu the menu's resource name
    /// @param shift how far the menu stands from its installed place
    void open_menu(const char* menu, oa::ui::kit::Point shift = {});

    /// Lets the layer draw into the window, once the run has opened it.
    void bind_window();

    /// Connects the room to the player's installed packages and registries.
    void offer_room_packages(LanRoom& room);

    /// Tells a guest that it has another release of the host's map pack.
    ///
    /// @param room the open room
    /// @return the sentence in the player's language, empty when the releases are the same
    ///         or this machine has no release of the pack
    [[nodiscard]] std::string other_pack_release(const LanRoom& room) const;

    /// Lets the pictures the menus' buttons draw go; the next menu reads
    /// them again.
    void release_pictures();

    // -- What shows ------------------------------------------------------------

    /// Tells whether a screen shows that takes every input.
    ///
    /// @return true while one shows
    [[nodiscard]] bool modal() const;

    /// Tells whether the window draws something of the layer over the frame,
    /// so that the game's cursor goes over it too.
    ///
    /// @return true while it does; false in a run without a window
    [[nodiscard]] bool over_frame() const;

    /// Tells whether what the window draws over the frame has the pointer, so
    /// that the game's resting cursor goes over it. Off the keys overlay the
    /// battle keeps its own cursor.
    ///
    /// @return true while it does; false in a run without a window
    [[nodiscard]] bool cursor_over_layer() const;

    /// Tells which of the battle room's buttons the pointer is on.
    ///
    /// @return the button, named without the layer's prefix; no name when it is on none
    [[nodiscard]] oa::ui::oa_layer::SetupPointed pointed_setup_button() const;

    /// Tells whether the keys overlay lies over the battle.
    ///
    /// @return true while it is open
    [[nodiscard]] bool overlay_shown() const;

    /// Returns the name of what takes input: the open screen's, or the
    /// menu's.
    ///
    /// @return the name
    [[nodiscard]] std::string screen_id() const;

    /// Returns the name of what takes input as the run reports it, with why
    /// the Library locks its games.
    ///
    /// @return the name, and the reason after it
    [[nodiscard]] std::string screen_line() const;

    /// Lists the controls of what the layer shows, the open screens' first
    /// and then the menu's own buttons (OaLayer::automation_controls), the one
    /// the menu's focus rests on marked.
    ///
    /// @param[in,out] controls the list they are added to
    void list_controls(std::vector<oa::app::AutomationControl>& controls) const;

    // -- Input -----------------------------------------------------------------

    /// Gives an event to the layer before anything of the game. An open
    /// screen takes every event, and the key that closed one stays taken
    /// until it is released.
    ///
    /// @param event the event
    /// @return whether the picture changed when the layer took it; nothing
    ///     when the game takes it
    [[nodiscard]] std::optional<bool> take_first(const MenuEvent& event);

    /// Gives a gamepad's action in a battle to the screens over it: the keys
    /// overlay opens and closes by it, and an open one pages, closes or leads
    /// to the key editor.
    ///
    /// @param action what the button means in the battle
    /// @return true when the battle does not see it
    [[nodiscard]] bool take_pad_action(oa::ui::pad_controls::Action action);

    /// Gives the wheel to the open page, one notch at a time. Positive is up.
    ///
    /// @param notches how far the wheel turned, positive towards the top
    /// @return true when the page took it
    [[nodiscard]] bool take_pad_stick(float notches);

    /// Moves the highlight of the menu's buttons with the pointer.
    ///
    /// @param event the move
    /// @return true when it moved
    bool hover(const MenuEvent& event);

    /// Gives an event to the menu's buttons.
    ///
    /// @param event the event
    /// @return true when one took it
    bool take(const MenuEvent& event);

    /// The question that holds a local battle until the player answers.
    static constexpr auto close_question = "close-battle";

    /// Asks whether to close the window and leave the current battle.
    void ask_close();

    /// Starts the online checks once the connection question has passed.
    void begin_online_entry();

    /// Consumes permission to open the online console.
    ///
    /// @return true once after every check passed
    [[nodiscard]] bool take_online_entry();

    /// Opens Settings: over the main menu or a panel of the front end, or
    /// beside a battle's own menu, which opens first from play.
    ///
    /// @return true when it opened
    bool open_settings();

    /// Opens the picture map browser over the battle room that is on screen,
    /// or over Brain Lab's setup screen while that is.
    void open_map_browser();

    /// Keeps where a recording was left, for the Library's Watch from.
    ///
    /// @param watched the recording
    /// @param place where it stood; a finished one keeps no place
    void left_recording(const std::filesystem::path& watched, const WatchedPlace& place);

    /// Opens the Library at Replays, with the player's recordings read again.
    ///
    /// @param watched the recording to select once it is listed; empty selects
    ///     what the Library does
    /// @param problem why that recording stopped by itself, which its row then
    ///     says; empty when it did not
    /// @return true when the Library is open
    bool open_recordings(const std::filesystem::path& watched = {}, std::string problem = {});

    /// Tells the War Room extension that a launched battle's results are up.
    ///
    /// The extension asks when the launch was For Fun, `file` is a recording
    /// and this start offers Core Prime. Share… opens the Library on that
    /// recording. Not now leaves the results.
    ///
    /// @param file the recording, empty when the battle wrote none
    void tell_recorded_battle(const std::filesystem::path& file);

    /// Brings the open screens up to date, once a frame.
    ///
    /// @return true when the frame under them has to be drawn again
    bool update();

    /// Puts Director's picture in place after the battle has stepped.
    ///
    /// A recording that is not following the fighting is left as the battle drew it.
    void aim_recording_camera();

    /// Tells whether an open screen's field takes typed text.
    ///
    /// @return true while it does
    [[nodiscard]] bool wants_text() const;

    /// Tells whether the shell is to start another game.
    ///
    /// @return true once the player chose one
    [[nodiscard]] bool switching() const;

    // -- Notices ---------------------------------------------------------------

    /// Asks a question over the current menu or battle.
    ///
    /// @param asked the question and its buttons
    /// @param answer what each button does
    void prompt(oa::ui::kit::Question asked, std::function<void(int32_t)> answer);

    /// Enables the mod the selected save needs and restarts to load it.
    ///
    /// @param folder the installed mod
    /// @param save the chosen battle
    void switch_for_load(const std::filesystem::path& folder, const std::filesystem::path& save);

    /// Shows what the played mod lacks and offers its folder.
    ///
    /// @param gaps what prevented the battle from starting
    void missing_mod_files(const oa::app::ModStartGaps& gaps);

    /// Shows a notice over the menu once no other screen is up.
    ///
    /// @param id its name in the run's report; a literal
    /// @param title its title
    /// @param body what it says
    /// @param offer_folder it has a button that shows the game's folder
    void notice(
        const char* id, const std::string& title, const std::string& body, bool offer_folder = false
    );

    /// Shows a notice at once, over the screen the player asked from.
    ///
    /// @param id its name in the run's report; a literal
    /// @param title its title
    /// @param body what it says
    void notice_now(const char* id, std::string title, std::string body);

    /// Tells the player that this folder has no Iron Plague data, and
    /// reports where the notice stands.
    void show_iron_plague_notice();

    /// Tells whether the pointer is over a button of the Iron Plague notice.
    ///
    /// @return true while it is
    [[nodiscard]] bool notice_button_hovered() const;

    // -- The welcome tour --------------------------------------------------------

    /// Opens the welcome tour over the main menu: at the language, or at
    /// online features where the setup before the game asked for one.
    ///
    /// @param stored the stored preferences, which hold the choice of online
    ///     features it opens with
    void open_tour(const oa::platform::preferences::Values& stored);

    /// Passes the stored choice of online features on: the language step says
    /// whether packs can be had, and a download of one stops once they are off.
    ///
    /// @param stored the stored preferences
    void follow_online(const oa::platform::preferences::Values& stored);

    /// Returns the tour's step.
    ///
    /// @return the step on screen; nothing while the tour is closed
    [[nodiscard]] std::optional<oa::ui::first_run::Step> tour_step() const;
    /// Tells whether the tour is the last part of a setup that began before
    /// the game was loaded, which keeps the system's pointer it began with.
    ///
    /// @return true while those steps show
    [[nodiscard]] bool setup_goes_on() const;

    /// Consumes what the player answered in the tour since the last call.
    [[nodiscard]] TourAnswer take_tour_answer();

    // -- The settings in effect ---------------------------------------------------

    /// Reads the settings in effect again, once the host has stored some,
    /// and puts the keyboard helpers in effect for the menus and the battle.
    void read_settings();

    /// Puts the colour-vision, shape-cue and spoken keys from the preferences
    /// file into effect. A battle that never opens a menu still follows them.
    void apply_access_file();

    /// Reads the player's keyboard again for the screens and the battle, once
    /// the system has changed its layout.
    void keyboard_changed();

    /// Returns how the window presents the game.
    ///
    /// @return the choices, the open dialog's own while it changes them
    [[nodiscard]] oa::ui::settings::MenuDisplay display() const;

    /// Returns whether a screen reader reads the window, as the settings say.
    [[nodiscard]] oa::platform::screen_reader::Preference reader() const;

    /// Returns the longest wait for an event before the next frame.
    ///
    /// @return the wait, in milliseconds
    [[nodiscard]] uint32_t frame_wait_ms() const;

    /// Tells whether Escape with nothing selected opens a menu.
    ///
    /// @return the choice; false without a profile
    [[nodiscard]] bool escape_opens_menu() const;

    // -- Photo mode, in a build with a window ------------------------------------

    /// @return the layer photo mode's panel opens on
    [[nodiscard]] oa::ui::oa_layer::OaLayer& layer() { return *layer_; }

    /// @return the actions the last key fired
    [[nodiscard]] std::span<const oa::ui::key_bindings::ActionEvent> fired() const;

    /// Tells whether a key means an action under the player's layout.
    ///
    /// @param action the action's id
    /// @param sdl_key the key code
    /// @param modifiers SDL_Keymod bits
    [[nodiscard]] bool
    key_means(std::string_view action, uint32_t sdl_key, uint16_t modifiers) const;

    /// Tells whether Settings still has the comma, which some menus read themselves.
    ///
    /// @return false once a layout moved Settings to another key
    [[nodiscard]] bool comma_opens_settings() const;

    /// Tells whether a key that goes down switches full screen, as the player's layout has it.
    ///
    /// @param event the key's press
    /// @return true for the chord of Full screen, while no editor waits for a key
    [[nodiscard]] bool switches_full_screen(const oa::ui::key_bindings::InputEvent& event) const;

    /// Gives a gamepad's button to photo mode's panel: the pad moves its
    /// focus, and what the button means there presses a control.
    ///
    /// @param event the button's press
    /// @param action what it means in photo mode
    /// @return true when the panel took it
    bool press_photo_panel(const MenuEvent& event, oa::ui::pad_controls::Action action);

    /// Returns the first key an action is bound to, as the screens write it.
    ///
    /// @param action the action's id
    /// @return the key, the engine's own where no layout has one; or empty
    [[nodiscard]] std::string key_text(std::string_view action);

    /// Opens or closes the keys overlay.
    void toggle_keys_overlay();

    /// Returns a stored preference.
    ///
    /// @param name its key
    /// @return its text, or empty where none is stored
    [[nodiscard]] std::string preference(std::string_view name) const;

    /// Stores a preference, unless it already holds the value.
    void keep_preference(std::string_view name, const std::string& value);

    /// @return the settings in effect
    [[nodiscard]] const oa::ui::engine_settings::EngineSettings& settings() const;

    /// Returns where the layer shows a rectangle of the game's frame.
    ///
    /// @param area left, top, width and height in the frame
    /// @return the same in the layer's pixels
    [[nodiscard]] std::array<int32_t, 4> on_layer(const std::array<int32_t, 4>& area) const;

    // -- Drawing ------------------------------------------------------------------

    /// Draws the menu's buttons into a composed frame and darkens it under
    /// an open screen. A run without a window has the screens drawn into it
    /// as well; with one, the window draws them in its own pixels.
    ///
    /// @param[in,out] frame the frame
    void draw(present::surface::Frame& frame);

  private:

    friend struct OaScreensProbe;
    struct Parts;
    std::unique_ptr<Parts> parts_;
    /// The layer the screens are on; null in a build without one.
    oa::ui::oa_layer::OaLayer* layer_{};
};

} // namespace oa::kingdoms::app
