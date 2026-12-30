// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The check for a new release and when it runs, for whichever game plays: the
// feed an earlier check stored is read at the first main menu, the first
// automatic check starts once that menu has settled, and another starts an
// hour after that one began. A game's own run, and the shell for a game it
// hosts (shell_updates.hpp), each keep one.
#pragma once

#include "oa/app/shell/start_options.hpp"
#include "oa/app/update/check.hpp"
#include "oa/app/update/checker.hpp"
#include "oa/platform/preferences.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace oa::app {

/// Returns where the player is, for the hour and for where a release may be
/// shown.
///
/// @param during_match a battle is played
/// @param at_menu the main menu is up
/// @return the place; a battle comes before the menu
[[nodiscard]] update::CheckPlace player_place(bool during_match, bool at_menu) noexcept;

/// One run's check for a new release, and its schedule.
struct UpdateSchedule {
    /// The worker. Empty until a check has somewhere to keep the feed.
    std::unique_ptr<update::Checker> checker;
    /// The snapshot last copied for the main thread.
    update::CheckSnapshot held{};
    /// The generation already copied into `held`.
    uint64_t seen_generation = 0;
    /// An automatic check has started this run, or --update-and-quit has
    /// started its one check. The hour is `automatic_began`, not this flag.
    bool ran = false;
    /// When the last automatic check of this run began, seconds since 1970.
    /// Empty until one starts. --update-and-quit leaves this empty.
    std::optional<int64_t> automatic_began;
    /// The schedule's clock, seconds since 1970. Empty reads the wall clock.
    /// A check sets it so an hour can pass without waiting.
    std::optional<int64_t> schedule_now;
    /// Settled main-menu frames in a row.
    uint32_t menu_frames = 0;
    /// The release number of the build the running check asked about.
    int64_t release = 0;
    /// A missing data folder has already been logged.
    bool logged_folder = false;

    /// Returns the schedule's clock.
    ///
    /// @return `schedule_now`, or the wall clock, seconds since 1970
    [[nodiscard]] int64_t now() const;

    /// Returns the folder checks keep the feed in. One that cannot be named is
    /// logged once.
    ///
    /// @param options the run's options, which may name the data folder
    /// @return the folder; nothing when the data folder cannot be named
    [[nodiscard]] std::optional<std::filesystem::path> folder(const StartOptions& options);

    /// Reads the feed an earlier check stored, with no request, unless a
    /// worker already has one: a release out is known at once. Never, and a
    /// run that may not check, read nothing.
    ///
    /// @param options the run's options
    /// @param values the preference values
    void read_stored(const StartOptions& options, const oa::platform::preferences::Values& values);

    /// Copies the worker's snapshot to `held` when it moved, and logs it.
    ///
    /// @return true when it moved
    bool take_snapshot();

    /// Returns when the check held reached its server, for the preferences.
    ///
    /// @return seconds since 1970; nothing for a check that is not finished or
    ///         that reached none
    [[nodiscard]] std::optional<int64_t> finished_at() const;

    /// Counts a frame of the main menu.
    ///
    /// @param settled the menu shows with nothing over it
    void count_menu_frame(bool settled);

    /// Tells whether the main menu has settled for the first automatic check.
    ///
    /// @return true once enough settled frames came in a row
    [[nodiscard]] bool menu_ready() const noexcept;

    /// Tells whether the automatic check starts now. The first of a run waits
    /// for the settled main menu; an hour later one starts wherever the player
    /// is.
    ///
    /// @param values the preference values
    /// @param place where the player is
    /// @return true when it is due
    [[nodiscard]] bool
    automatic_due(const oa::platform::preferences::Values& values, update::CheckPlace place) const;

    /// Starts a check, unless this run may not check, the player chose Never,
    /// or a battle is played: an asked check waits that out, and so does the
    /// first automatic one. An automatic check starts only when it is due.
    ///
    /// @param options the run's options
    /// @param values the preference values
    /// @param place where the player is
    /// @param asked the player asked for it
    void start(
        const StartOptions& options,
        const oa::platform::preferences::Values& values,
        update::CheckPlace place,
        bool asked
    );

  private:

    /// Tells whether the worker is checking.
    [[nodiscard]] bool checking() const;

    /// Makes the worker when there is none.
    ///
    /// @param options the run's options
    /// @return false when there is nowhere to keep the feed
    bool make_checker(const StartOptions& options);
};

} // namespace oa::app
