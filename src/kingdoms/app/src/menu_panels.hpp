// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/platform/options.hpp"

#include <map>
#include <optional>

namespace oa::kingdoms::app {

struct Campaign;
class GameSound;

/// Owns the front end between visits to the menu. Records stay live while
/// the destination's desktop is handling input.
class MenuPanels final : public menu::MenuSession {
  public:

    /// Binds the current game for the lifetime of the menu.
    /// @param store mounted game files
    /// @param options session preferences shared with the battle and audio services
    /// @param sound session mixer when audio is available
    MenuPanels(
        const AssetStore& store, const platform::Options& options, GameSound* sound = nullptr
    );
    /// Releases the last panel and its controls.
    ~MenuPanels() override;
    /// Builds the selected screen in the reserved storage.
    void open(menu::Destination target, void* storage, int32_t mode, uint32_t service) override;
    /// Refreshes the active book after playback. Returns the requested chooser file
    /// once, leaving the book in place when that file is absent.
    /// @param[in,out] campaign installed books and active chooser
    /// @param accounts known players and their chapter marks
    [[nodiscard]] std::string_view refresh_book(
        Campaign& campaign, const std::map<std::pair<std::string, std::string>, uint32_t>& accounts
    );
    /// Suspends the menu music for a film, or resumes it after playback.
    void pause(int32_t value) override;
    /// Releases pointer capture and asks the shell to close the game.
    void exit_front() override;
    std::optional<formats::gui::Widget> root{};
    std::string problem{};
    bool network_missing{};

  private:

    GameSound* sound_{};
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::app
