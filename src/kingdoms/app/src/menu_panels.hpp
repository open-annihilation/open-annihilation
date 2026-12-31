// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::kingdoms::app {

struct Campaign;
class GameSound;

/// The group of the options that belongs to the Boneyards.
inline constexpr std::string_view boneyards_options = "Boneyards";

/// The words the list of games shows about the Boneyards, once.
struct Promotion {
    std::string text{};
    int32_t x{}, y{}; ///< the point the words are about
    int32_t width{};
    std::string option{}; ///< the option in `boneyards_options` that says they were shown
    std::string value{};  ///< its value from then on
};

/// Owns the front end between visits to the menu. Records stay live while
/// the destination's desktop is handling input.
class MenuPanels final : public menu::MenuSession {
  public:

    /// Binds the current game for the lifetime of the menu.
    /// @param store mounted game files
    /// @param options session preferences shared with the battle and audio services
    /// @param services the run's, which hold the unit limit
    /// @param profile the profile the run plays, or null
    /// @param sound session mixer when audio is available
    MenuPanels(
        const AssetStore& store,
        const platform::Options& options,
        const oa::ui::game_switch::GameServices& services,
        const oa::data::mod_profile::ModProfile* profile,
        GameSound* sound = nullptr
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
    /// What the list of games opened last has to say; empty once it was shown.
    std::optional<Promotion> promotion{};

  private:

    GameSound* sound_{};
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::app
