// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The boxes a network battle opens over the battlefield: Diplomacy and Control.
#pragma once

#include "menu_controls.hpp"
#include "widget_desk.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/ingame_menus/menu_actions.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

struct MenuEvent;
class GameSound;

/// Moves a screen, with everything inside it, to the middle of the battlefield:
/// left of the side panel and above the bottom bar.
/// @param[in,out] root the screen; the controls' places are absolute too
/// @param width display width
/// @param height display height
void centre_in_battlefield(formats::gui::Widget& root, int32_t width, int32_t height);

/// Reads an installed screen of a network battle, gives its captions the words
/// of the game's language and centres it in the battlefield.
/// @param store the installation's files
/// @param file the screen's name, without folder and extension
/// @param width display width
/// @param height display height
/// @param[out] root the screen
/// @return empty on success or why the screen could not be read
[[nodiscard]] std::string read_network_box(
    const AssetStore& store,
    const char* file,
    int32_t width,
    int32_t height,
    formats::gui::Widget& root
);

/// Looks up the setup block a player's information reference names.
struct PlayerInfoSource {
    void* context{};
    KingdomsPlayerInfo& (*info)(void*, oa_ref32 player_info){};
};

/// An installed screen over the battlefield whose check boxes and buttons take presses.
///
/// The battle goes on under it. What the buttons do belongs to the screen. The
/// message boxes it opens stand in front of it, the newest in front of the others.
class NetworkBox {
  public:

    /// Releases the screen and its records.
    virtual ~NetworkBox();
    NetworkBox(const NetworkBox&) = delete;
    NetworkBox& operator=(const NetworkBox&) = delete;

    /// Darkens the picture drawn so far.
    using Dim = std::function<void()>;

    /// Draws the box over the frame, and the open messages over it. Only the front one stays bright.
    /// @param store the installation's files
    /// @param[in,out] frame destination
    /// @param[in,out] cache picture and font cache
    /// @param dim called once, before the box in front of all the others is drawn
    /// @return empty on success or what could not be drawn
    [[nodiscard]] std::string
    draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache, const Dim& dim);

    /// Gives the box and its messages the session's mixer.
    /// @param sound the mixer, null for none; it outlives the box
    /// @param beneath the sounds the screens under the box name, which decide whether
    /// a key that closes the box is heard (outlasts_box)
    void sound_through(GameSound* sound, std::vector<std::string> beneath);

    /// Takes one event of the pointer or the keyboard. A press acts on the
    /// control under it: a check box changes, a button runs. Enter and Escape press
    /// the buttons the screen's help text names for them. A move puts the help of the
    /// control under it in the help line. An open message has all of them until it is
    /// answered.
    /// @param event the event, in the frame's coordinates
    /// @return the control's name, "OK", "Yes" or "No" for an answer, or empty when
    /// the event pressed none
    std::string take(const MenuEvent& event);

    /// Fills the rows again when a player has come or gone since the last fill.
    /// Called on every frame of the battle, after its records are read.
    /// @return whether the rows were filled again
    bool follow_players();

    /// @return whether a button closed the box
    [[nodiscard]] bool closed();

    /// @return the screen in the frame's coordinates
    [[nodiscard]] const formats::gui::Widget& root() const noexcept { return root_; }

    /// @return the word the battle's log lines begin with
    [[nodiscard]] std::string_view title() const noexcept { return title_; }

    /// One line naming the box's place, its buttons and each shown row's boxes,
    /// with what the help line says and the words and buttons of the message in front.
    [[nodiscard]] std::string describe() const;

  protected:

    /// @param title the word the battle's log lines begin with
    /// @param players the match's player information
    NetworkBox(std::string_view title, const PlayerInfoSource& players);

    /// Reads the screen and builds its records.
    /// @param store the installation's files, which outlive the box
    /// @param record_bytes size of the root's record, which begins with its window
    /// @return empty on success or why the screen could not be read
    [[nodiscard]] std::string load(
        const AssetStore& store,
        const char* file,
        int32_t width,
        int32_t height,
        uint32_t record_bytes
    );

    /// Runs the handler of an activated button.
    virtual void run_button(oa_ref32 button) = 0;
    /// Runs the screen's check of the number of players, which fills the rows
    /// again and opens a notice when it has changed.
    virtual void check_players() = 0;
    /// Takes the answer to a question, once its message has closed.
    /// @param choice the button's number: Yes 4, No 8
    virtual void answered(int32_t choice);

    /// @return the root's record as the screen's own type
    template <class Record>
    Record& record() {
        return *reinterpret_cast<Record*>(&desk_->window(desk_->root()));
    }

    /// @return services that read player information and name side logos
    [[nodiscard]] ui::ingame_menus::AllianceHooks row_hooks();
    /// @return services for the screens' button handlers
    [[nodiscard]] ui::ingame_menus::ActionHooks action_hooks(void* context);

    std::string_view title_;
    PlayerInfoSource players_;
    formats::gui::Widget root_{};
    std::unique_ptr<WidgetDesk> desk_{};
    ui::gui::WidgetHooks widgets_{};
    ui::gui::ToolkitHooks toolkit_{};
    ui::frontend::screens::ScreenHooks screen_{};
    ui::frontend::screens::ScreenMenuState state_{};
    /// Words and message boxes. Its context is the NetworkBox.
    ui::frontend::DialogHooks dialogs_{};

  private:

    /// A message box in front of the screen.
    struct Message;

    /// Opens a message in front of the box and of the messages already open.
    /// @param text the message, or the word it is looked up by
    /// @param kind the box's buttons: OK 1, Yes and No 4
    /// @param asks whether the answer goes to answered()
    void show_message(const char* text, int32_t kind, bool asks);
    /// Gives an event to the message in front.
    /// @param event the event, in the frame's coordinates
    /// @return the pressed button's name, or empty while the message stays open
    std::string answer(const MenuEvent& event);
    /// Draws the box alone.
    [[nodiscard]] std::string
    draw_box(AssetStore& store, present::surface::Frame& frame, PictureCache& cache);
    /// Presses the control under a point.
    /// @param x column in the frame
    /// @param y row in the frame
    /// @return the control's name, or empty when none is there
    std::string press(int32_t x, int32_t y);
    /// Presses the button the screen names for a key.
    /// @param button the button's name, or empty for a key the screen does not use
    /// @return the button's name, or empty when the screen has no such button in reach
    std::string press_named(const std::string& button);
    /// Finds the help of the control under the pointer.
    /// @return the words, or empty over the bare screen and outside it
    [[nodiscard]] std::string help_here();

    const AssetStore* store_{};
    GameSound* sound_{};
    std::vector<std::string> beneath_{};
    int32_t width_{};
    int32_t height_{};
    int32_t pointer_x_{};
    int32_t pointer_y_{};
    std::string help_{}; ///< what the help line says
    std::vector<std::unique_ptr<Message>> messages_;
};

} // namespace oa::kingdoms::app
