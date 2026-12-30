// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A new release while a game the shell hosts plays (Kingdoms): the check on
// the schedule every run keeps (schedule.hpp), and
// the question, the download, the update centre, the install and the way back
// (flow.hpp), on the hosted game's layer and in its Settings.
#pragma once

#include "oa/app/update/flow.hpp"

#include "oa/app/shell/start_options.hpp"
#include "oa/app/update/check.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace oa::app {

/// One turn's way with a new release, in the game that plays it.
class ShellUpdates final : public oa::ui::game_switch::GameUpdates {
  public:

    /// Reads the preferences, and settles a start that went back to the kept
    /// version in them. Nothing is asked of the network yet.
    ///
    /// @param options the run's options, which outlive this
    /// @param settings_file the preferences both games share; empty keeps none
    ShellUpdates(const StartOptions& options, std::filesystem::path settings_file);

    /// Stops a check and a download, which goes on at the next start.
    ~ShellUpdates() override;

    bool paint(oa::ui::engine_settings::Dialog& dialog) override;
    /// Reads the preferences again first. Does nothing before the game's first
    /// frame, when there is no layer to ask on.
    void take(
        oa::ui::engine_settings::Dialog& dialog, oa::ui::engine_settings::DialogAction action
    ) override;
    /// Reads the preferences again. Never stops a check under way, and another
    /// channel is checked at once.
    void keep(const oa::ui::engine_settings::Dialog& dialog) override;
    /// The check on the schedule waits while an expansion asks for its own.
    [[nodiscard]] bool tick(const oa::ui::game_switch::UpdateScene& scene) override;
    [[nodiscard]] std::string note() override;
    bool focus_pill(bool on) override;
    /// Does nothing before the game's first frame.
    void press_pill() override;
    /// A run that never asks the feed goes on. The others take an answer only
    /// from after the request, never one kept from before.
    [[nodiscard]] oa::ui::game_switch::EntryUpdate
    entry(oa::ui::game_switch::EntryAction action) override;

    /// Ends the run, once the game has closed and no other follows it: hands a
    /// scheduled release, or the way back, to the helper. A start the player
    /// ended before the main menu takes its count back.
    ///
    /// @return the program's exit status
    [[nodiscard]] int finish();

  private:

    /// Reads the preferences again, which the game and its Settings also write.
    /// A file that cannot be read keeps the values last read, and is logged.
    ///
    /// @return false when the file could not be read, so that nothing is
    ///         written over it
    [[nodiscard]] bool read();

    /// The hosted game, as the flow sees it.
    class Game;

    const StartOptions* options_;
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
