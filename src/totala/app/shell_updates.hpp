// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check for a new release while a game the shell hosts plays (Kingdoms):
// on the schedule Total Annihilation's run keeps too (update_schedule.hpp) and
// when the player asks, and the same Updates section in its Settings. Such a
// game opens a release's page. Downloading and installing one belong to Total
// Annihilation's run.
#pragma once

#include "update_schedule.hpp"

#include "oa/app/app.hpp"
#include "oa/app/update/check.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <filesystem>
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

    /// Starts a check.
    ///
    /// @param values the preferences it reads, whose Never starts none
    /// @param asked the player asked for it
    void start(const oa::platform::preferences::Values& values, bool asked);

    const Options* options_;
    std::filesystem::path settings_file_;
    oa::platform::preferences::Values values_{}; ///< the preferences as last read
    UpdateSchedule check_{};                     ///< the check and its schedule
    std::optional<int64_t> read_at_{};           ///< when the preferences were last read
    update::CheckPlace place_{update::CheckPlace::elsewhere}; ///< the player's at the last tick
};

} // namespace oa::app
