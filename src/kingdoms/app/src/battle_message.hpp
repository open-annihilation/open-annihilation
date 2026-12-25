// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A message box the game shows over a battle that goes on under it.
#pragma once

#include "menu_controls.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

class GameSound;

/// An installed message box in the middle of the battlefield, with OK or with Yes and No.
class BattleMessage {
  public:

    /// The numbers of the buttons an answer names. The first two also name a box's form.
    static constexpr int32_t ok = 1, yes = 4, no = 8;

    /// Loads the box and gives it the keyboard.
    /// @param store the installation's files
    /// @param text the message, or the word it is looked up by
    /// @param form the box's buttons: `ok`, or `yes` for Yes and No
    /// @param width display width
    /// @param height display height
    /// @param sound plays the buttons' sounds; null for a silent box
    /// @param beneath the sounds the screens under the box name, which decide whether
    /// a key that closes the box is heard (outlasts_box)
    /// @throws std::runtime_error when the box cannot be read
    BattleMessage(
        const AssetStore& store,
        const char* text,
        int32_t form,
        int32_t width,
        int32_t height,
        GameSound* sound = nullptr,
        std::vector<std::string> beneath = {}
    );
    BattleMessage(const BattleMessage&) = delete;
    BattleMessage& operator=(const BattleMessage&) = delete;

    /// Gives the box an event of the pointer or the keyboard.
    /// @param event the event, in the frame's coordinates
    /// @return the pressed button's number once the box has closed, or empty while it is open
    std::optional<int32_t> take(const MenuEvent& event);

    /// Draws the box as the pointer has left it.
    /// @param store the installation's files
    /// @param[in,out] frame destination
    /// @param[in,out] cache picture and font cache
    /// @return empty on success or what could not be drawn
    [[nodiscard]] std::string
    draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache) const;

    /// Writes the place of each button and the message, for the battle's log.
    /// @param[in,out] line where they are written
    /// @param verb the word before the message, such as "asks"
    void describe(std::ostream& line, std::string_view verb) const;

    /// @return the box in the frame's coordinates
    [[nodiscard]] const formats::gui::Widget& root() const noexcept { return screen_.root; }

    /// @param choice a button's number
    /// @return the button's name: "OK", "Yes" or "No"
    [[nodiscard]] static std::string_view button_name(int32_t choice) noexcept;

  private:

    ui::screens_dialogs::Display display_{};
    ui::screens_dialogs::Screen screen_{display_};
    std::unique_ptr<MenuInput> input_{};
};

} // namespace oa::kingdoms::app
