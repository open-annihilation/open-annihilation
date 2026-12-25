// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The box of a unit type's speed, acceleration, turn rate and build picture.
#pragma once

#include "widget_desk.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

/// The installed unit information screen in the middle of the battlefield. The battle
/// goes on under it.
class UnitInfoBox {
  public:

    /// Loads the screen without a unit.
    /// @param store the installation's files
    /// @param width display width
    /// @param height display height
    /// @param sound plays the button's sound; null for a silent box
    /// @param beneath the sounds the screens under the box name, which decide whether
    /// a key that closes the box is heard (outlasts_box)
    /// @throws std::runtime_error when the screen cannot be read
    UnitInfoBox(
        const AssetStore& store,
        int32_t width,
        int32_t height,
        GameSound* sound,
        std::vector<std::string> beneath
    );
    UnitInfoBox(const UnitInfoBox&) = delete;
    UnitInfoBox& operator=(const UnitInfoBox&) = delete;

    /// The last of this box and the battle menu to open takes the next press.
    bool over_menu{};

    /// @return the window record the figures are written to
    [[nodiscard]] ui::hud::UnitInfoDialog& dialog();

    /// @return the services that read the box's windows
    [[nodiscard]] ui::gui::DesktopRecords records() const { return desk_.records(); }

    /// Writes a control's words.
    /// @param[in,out] control a window of this box
    /// @param text the words, null for none
    /// @param style the words' alignment and shadow
    void write(KingdomsWindow& control, const char* text, int32_t style);

    /// Gives a control one frame of a picture file.
    /// @param[in,out] control a window of this box
    /// @param file the picture file under `anims/`
    /// @param sequence the sequence in it
    /// @param frame the frame's number
    /// @param mode how the frame is drawn, as screen files number it
    void show_picture(
        KingdomsWindow& control, const char* file, const char* sequence, int32_t frame, int32_t mode
    );

    /// Takes what was written to the windows over to the picture.
    void apply() { desk_.apply(); }

    /// Gives the box an event of the pointer or the keyboard.
    /// @param event the event, in the frame's coordinates
    /// @return whether its button closed the box
    bool take(const MenuEvent& event);

    /// Draws the box as the pointer has left it.
    /// @param store the installation's files
    /// @param[in,out] frame destination
    /// @param[in,out] cache picture and font cache
    /// @return empty on success or what could not be drawn
    [[nodiscard]] std::string
    draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache) const;

    /// Writes the box's place, the place of its button and each figure, for the battle's log.
    /// @param[in,out] line where they are written
    void describe(std::ostream& line) const;

    /// @return the box in the frame's coordinates
    [[nodiscard]] const formats::gui::Widget& root() const noexcept { return root_; }

  private:

    /// Reads the screen in the words of the game's language and centres it.
    static formats::gui::Widget read(const AssetStore& store, int32_t width, int32_t height);

    formats::gui::Widget root_;
    WidgetDesk desk_;
    MenuInput input_;
};

} // namespace oa::kingdoms::app
