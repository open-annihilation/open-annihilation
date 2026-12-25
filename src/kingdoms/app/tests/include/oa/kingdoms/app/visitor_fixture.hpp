// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A player who goes from the main menu to a battle room by clicks and keys,
// without a window. For tests that follow what is typed on the way.

#pragma once

#include "oa/kingdoms/app/extension.hpp"

#include <filesystem>
#include <memory>
#include <string_view>

namespace oa::kingdoms::app::fixture {

/// One copy of the installed game on an address of this machine. Talk sent before the
/// battle room opens fails the test.
class Visitor {
  public:

    /// Finds the installed game and starts nothing yet.
    Visitor();

    /// Ends the game.
    ~Visitor();

    Visitor(const Visitor&) = delete;
    Visitor& operator=(const Visitor&) = delete;

    /// The installed game's folder.
    [[nodiscard]] const std::filesystem::path& folder() const;

    /// The hooks an extension of the game fills. Fill them before the game starts.
    [[nodiscard]] Extension& online();

    /// Starts the game and opens the list of network games.
    ///
    /// @param address the last part of this copy's own loopback address
    /// @return whether the list is open
    bool start_at_games(int address);

    /// Whether a connection screen is in front.
    [[nodiscard]] bool on(std::string_view screen) const;

    /// Runs frames until a connection screen is in front, 90 at most.
    bool wait_for(std::string_view screen);

    /// Runs one frame, which takes the waiting input.
    void frame();

    /// Moves to a point of the game's picture, then presses and releases there.
    void click(int x, int y);

    /// Presses a key and lets it go.
    ///
    /// @param code the key, one of menu_keys or a printable character
    void press(int code);

    /// Presses a control of the screen in front by its name.
    void select(std::string_view name);

    /// Fills a field and checks what it shows.
    ///
    /// @param name the field
    /// @param text what to type
    /// @param whole gives all of it at once, as a paste does; otherwise the first letter is a key
    void fill(std::string_view name, std::string_view text, bool whole = false);

    /// Brings a guest into the room this player hosts, by the list and the password box.
    /// Both lines are empty, Enter says nothing, and each then hears only the other's greeting.
    ///
    /// @param address this player's address; the guest takes the next one
    /// @param password the room's password
    void meet_guest(int address, std::string_view password);

    /// Leaves the extension's screens for good.
    void leave_online();

  private:

    struct State;
    std::unique_ptr<State> state;
};

} // namespace oa::kingdoms::app::fixture
