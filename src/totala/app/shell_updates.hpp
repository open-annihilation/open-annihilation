// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check for a new release while a game the shell hosts plays (Kingdoms):
// at its first settled main menu, every hour after that and when the player
// asks, as Total Annihilation's run makes it (runtime_update.cpp), and the
// same Updates section in its Settings. Such a game opens a release's page.
// Downloading and installing one belong to Total Annihilation's run.
#pragma once

#include "update_page.hpp"

#include "oa/app/app.hpp"
#include "oa/app/update/checker.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace oa::app {

/// One turn's check and what its Settings say of it.
class ShellUpdates {
  public:

    /// Reads the preferences. Nothing is asked of the network yet.
    ///
    /// @param options the run's options, which outlive this
    /// @param settings_file the preferences both games share; empty keeps none
    ShellUpdates(const Options& options, std::filesystem::path settings_file);

    /// Returns the functions a hosted game's menus and Settings call. They
    /// are called with this, which outlives them.
    ///
    /// @return the functions
    [[nodiscard]] oa::ui::game_switch::UpdateHooks hooks();

    /// Fills Updates as Settings opens, and again when the check moved or the
    /// player chose another way to check.
    ///
    /// @param[in,out] dialog the open dialog
    /// @return true when the page shows something else than before
    bool paint(oa::ui::engine_settings::Dialog& dialog);

    /// Does what a button of Updates asks.
    ///
    /// @param[in,out] dialog the open dialog
    /// @param action the button's action
    /// @return the release's page to open; empty when none is to be opened
    [[nodiscard]] oa::ui::game_switch::ReleasePage
    take(oa::ui::engine_settings::Dialog& dialog, oa::ui::engine_settings::DialogAction action);

    /// Follows what OK stored: Never stops a check, and another channel is
    /// looked at once.
    ///
    /// @param dialog the dialog OK closed
    void keep(const oa::ui::engine_settings::Dialog& dialog);

    /// Reads the check and starts the automatic one when it is due.
    ///
    /// @param at_menu the main menu is shown with nothing over it
    /// @param in_match a battle is played
    void tick(bool at_menu, bool in_match);

  private:

    /// Reads the preferences again, which the game and its Settings also write.
    /// A file that cannot be read keeps the values last read, and is logged.
    ///
    /// @return false when the file could not be read, so that nothing is
    ///         written over it
    [[nodiscard]] bool read();

    /// Writes the preferences. A file that cannot be written is logged: a
    /// check never ends a game.
    void store();

    /// Tells whether this run may ask the network: the setup is done, and
    /// someone plays or a feed was named.
    [[nodiscard]] bool may_check() const;

    /// Starts a check.
    ///
    /// @param values the preferences it reads, whose Never starts none
    /// @param asked the player asked for it
    void start(const oa::platform::preferences::Values& values, bool asked);

    /// Makes the worker.
    ///
    /// @return false when the data folder cannot be named
    bool make_checker();

    const Options* options_;
    std::filesystem::path settings_file_;
    oa::platform::preferences::Values values_{}; ///< the preferences as last read
    std::unique_ptr<update::Checker> checker_{}; ///< empty until a check has somewhere to keep it
    update::CheckSnapshot held_{};               ///< the check as last read
    std::optional<int64_t> automatic_began_{};   ///< when the last automatic check began
    std::optional<int64_t> read_at_{};           ///< when the preferences were last read
    uint32_t menu_frames_{};                     ///< settled frames of the main menu in a row
    bool in_match_{};                            ///< a battle was played at the last tick
    bool told_folder_{};                         ///< a missing data folder has been logged
};

} // namespace oa::app
