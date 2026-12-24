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

namespace oa::kingdoms::app {

struct MenuEvent;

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
/// The battle goes on under it. What the buttons do belongs to the screen.
class NetworkBox {
  public:

    /// Releases the screen and its records.
    virtual ~NetworkBox();
    NetworkBox(const NetworkBox&) = delete;
    NetworkBox& operator=(const NetworkBox&) = delete;

    /// Darkens the picture drawn so far.
    using Dim = std::function<void()>;

    /// Draws the box over the frame.
    /// @param store the installation's files
    /// @param[in,out] frame destination
    /// @param[in,out] cache picture and font cache
    /// @param dim called once, before the box in front of all the others is drawn
    /// @return empty on success or what could not be drawn
    [[nodiscard]] virtual std::string
    draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache, const Dim& dim);

    /// Takes one event of the pointer or the keyboard. A press acts on the
    /// control under it: a check box changes, a button runs. Escape presses the
    /// button the screen's help text names for it.
    /// @param event the event, in the frame's coordinates
    /// @return the control's name, empty when the event pressed none
    virtual std::string take(const MenuEvent& event);

    /// @return whether a button closed the box
    [[nodiscard]] bool closed();

    /// @return the screen in the frame's coordinates
    [[nodiscard]] const formats::gui::Widget& root() const noexcept { return root_; }

    /// @return the word the battle's log lines begin with
    [[nodiscard]] std::string_view title() const noexcept { return title_; }

    /// One line naming the box's place, its buttons and each shown row's boxes.
    [[nodiscard]] virtual std::string describe() const;

  protected:

    /// @param title the word the battle's log lines begin with
    /// @param players the match's player information
    NetworkBox(std::string_view title, const PlayerInfoSource& players)
        : title_(title), players_(players) {}

    /// Reads the screen and builds its records.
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
    ui::frontend::DialogHooks dialogs_{};

    /// Draws the box alone.
    [[nodiscard]] std::string
    draw_box(AssetStore& store, present::surface::Frame& frame, PictureCache& cache);

  private:

    /// Presses the control under a point.
    /// @param x column in the frame
    /// @param y row in the frame
    /// @return the control's name, or empty when none is there
    std::string press(int32_t x, int32_t y);
    /// Presses the button the screen names for Escape.
    /// @return the button's name, or empty when the screen names none
    std::string escape();
};

} // namespace oa::kingdoms::app
