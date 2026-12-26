// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A new release while a game the shell hosts plays (Kingdoms): the check on
// the schedule Total Annihilation's run keeps too (update_schedule.hpp), and
// the question, the download, the update centre, the install and the way back
// (update_flow.hpp), on the hosted game's layer and in its Settings.
#pragma once

#include "update_flow.hpp"

#include "oa/app/app.hpp"
#include "oa/app/update/check.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace oa::app {

/// One turn's way with a new release, in the game that plays it.
class ShellUpdates {
  public:

    /// Reads the preferences, and settles a start that went back to the kept
    /// version in them. Nothing is asked of the network yet.
    ///
    /// @param options the run's options, which outlive this
    /// @param settings_file the preferences both games share; empty keeps none
    ShellUpdates(const Options& options, std::filesystem::path settings_file);

    /// Stops a check and a download, which goes on at the next start.
    ~ShellUpdates();
    ShellUpdates(const ShellUpdates&) = delete;
    ShellUpdates& operator=(const ShellUpdates&) = delete;

    /// Returns the functions a hosted game's menus and Settings call. They
    /// are called with this, which outlives them.
    ///
    /// @return the functions
    [[nodiscard]] oa::ui::game_switch::UpdateHooks hooks();

    /// Ends the run, once the game has closed and no other follows it: hands a
    /// scheduled release, or the way back, to the helper. A start the player
    /// ended before the main menu takes its count back.
    ///
    /// @return the program's exit status
    [[nodiscard]] int finish();

  private:

    /// Fills Updates as Settings opens, and again when the state moved or the
    /// player chose another way to check.
    ///
    /// @param[in,out] dialog the open dialog
    /// @return true when the page shows something else than before
    bool paint(oa::ui::engine_settings::Dialog& dialog);

    /// Follows what OK stored: Never stops a check, and another channel is
    /// looked at once.
    ///
    /// @param dialog the dialog OK closed
    void follow_ok(const oa::ui::engine_settings::Dialog& dialog);

    /// Reads the check, starts the automatic one when it is due, and moves
    /// the download and its windows on.
    ///
    /// @param scene where the game stands
    /// @return true when the game is to close
    [[nodiscard]] bool tick(const oa::ui::game_switch::UpdateScene& scene);

    /// Takes a fresh answer for the game's own update question.
    ///
    /// @param action the game's request
    /// @return what the game must show next
    [[nodiscard]] oa::ui::game_switch::EntryUpdate entry(oa::ui::game_switch::EntryAction action);

    /// Reads the preferences again, which the game and its Settings also write.
    /// A file that cannot be read keeps the values last read, and is logged.
    ///
    /// @return false when the file could not be read, so that nothing is
    ///         written over it
    [[nodiscard]] bool read();

    /// The hosted game, as the flow sees it.
    class Game;

    const Options* options_;
    std::filesystem::path settings_file_;
    oa::platform::preferences::Values values_{}; ///< the preferences as last read
    UpdateRecord record_{};                      ///< the check, the download and the install
    std::unique_ptr<UpdateGame> game_;           ///< the game the flow stands in
    UpdateFlow flow_{record_};
    oa::ui::game_switch::UpdateScene scene_{}; ///< the game, as at the last tick
    std::optional<int64_t> read_at_{};         ///< when the preferences were last read
    bool closing_{};                           ///< the game was asked to close
    int status_{};                             ///< the exit status it closes with
    /// While an expansion asks, the normal update question waits.
    std::optional<oa::ui::game_switch::EntryResult> entry_result_{};
    uint64_t entry_generation_{}; ///< last check before the request
    int64_t entry_began_{};       ///< start of the wait, in milliseconds
};

} // namespace oa::app
