// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Open Annihilation buttons of the menu on screen: which there are,
// where they stand on Kingdoms' own menus, and the one the keys rest on.
// The OA layer draws them and takes the pointer; the menus' keys walk them.
#pragma once

#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"

#include <optional>
#include <string>

namespace oa::kingdoms::app {

/// The kit's key a menu event presses: a navigation key, or the gamepad
/// button that stands for one.
///
/// @param event the event
/// @param shift Shift is held, which turns Tab back
/// @return the key, or nothing for any other event
[[nodiscard]] std::optional<oa::ui::kit::Key> kit_key_of(const MenuEvent& event, bool shift);

/// The buttons of the menu on screen.
class MenuMarks {
  public:

    /// What a button does.
    using Action = oa::ui::game_switch::Action;

    /// What a key did.
    struct Answer {
        bool taken{};    ///< the buttons took it
        Action action{}; ///< what the pressed button asks; none for a move
    };

    /// Takes the buttons of a menu that opens, with none focused.
    ///
    /// @param menu the menu's resource name
    /// @param shift how far the menu stands from its installed place
    void open(const char* menu, oa::ui::kit::Point shift = {});

    /// Reads the buttons' words again, in the language shown now.
    void relabel();

    /// Returns the menu and its buttons.
    ///
    /// @return the menu; its focus is −1 while no button has it
    [[nodiscard]] const oa::ui::game_switch::Screen& menu() const noexcept { return menu_; }

    /// Returns the menu's name.
    ///
    /// @return the resource name; empty before the first menu
    [[nodiscard]] std::string name() const { return menu_.id != nullptr ? menu_.id : ""; }

    /// Tells whether this is a battle's own menu or its exit panel.
    ///
    /// @return true for either, also where the main menu previews them
    [[nodiscard]] bool in_battle() const noexcept { return in_battle_; }

    /// Returns the main menu's buttons with their words, for a reader.
    ///
    /// @return the list; empty on every other menu
    [[nodiscard]] const oa::ui::kit::DisplayList& buttons() const noexcept { return list_; }

    /// Returns where a button stands on the menu's picture.
    ///
    /// @param action what the button does
    /// @return its square; empty where the menu has no such button
    [[nodiscard]] oa::ui::kit::Rect place(Action action) const noexcept;

    /// Tells whether the focused button does something.
    ///
    /// @param action what it would do
    /// @return true while the focus rests on it
    [[nodiscard]] bool focused(Action action) const noexcept;

    /// Returns the help line: the focused button's words, or the menu's own.
    ///
    /// @param fallback the menu's own line
    /// @return the line
    [[nodiscard]] std::string help_text(const std::string& fallback) const;

    /// Moves the focus to the button under the pointer, or to none.
    ///
    /// @param x column on the menu's picture
    /// @param y row on the menu's picture
    /// @return true when the focus moved
    bool point(int x, int y) noexcept;

    /// Takes the focus from the buttons.
    void leave() noexcept { menu_.focus = -1; }

    /// Walks the buttons, or presses the focused one.
    ///
    /// @param key the key
    /// @return what it did
    Answer key(oa::ui::kit::Key key);

  private:

    oa::ui::game_switch::Screen menu_{};
    oa::ui::kit::DisplayList list_{};
    bool in_battle_{};
};

} // namespace oa::kingdoms::app
