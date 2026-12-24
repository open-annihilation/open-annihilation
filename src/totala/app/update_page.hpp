// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the check for a new release and Settings' Updates share between the
// games: the feed a run reads, where a check keeps it, and the painting of
// the page. Total Annihilation's run calls them itself
// (runtime_update*.cpp); the shell calls them for Kingdoms
// (shell_updates.hpp).
#pragma once

#include "oa/app/app.hpp"
#include "oa/app/update/build.hpp"
#include "oa/app/update/centre.hpp"
#include "oa/app/update/check.hpp"
#include "oa/app/update/checker.hpp"
#include "oa/data/engine_feed/feed.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings/dialog.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace oa::app {

/// Returns the wall clock.
///
/// @return seconds since 1970
[[nodiscard]] int64_t wall_seconds();

/// Returns the feed this run checks. A named feed is a test feed. The testing
/// channel reads the file beside the stable feed, or beside the named one.
///
/// @param options the run's options
/// @param values the preference values, which hold the channel
/// @return the feed and its keys
[[nodiscard]] update::Source
update_source(const Options& options, const oa::platform::preferences::Values& values);

/// Returns this program's build. The base path is cached for the process.
///
/// @return the build
[[nodiscard]] update::ThisBuild program_build();

/// Returns the folder checks keep the feed in, `<data>/updates`.
///
/// @param options the run's options, which may name the data folder
/// @param[out] failure why the data folder cannot be named; otherwise left alone
/// @return the folder; nothing when the data folder cannot be named
[[nodiscard]] std::optional<std::filesystem::path>
updates_folder(const Options& options, std::string& failure);

/// Tells whether a run may ask the network for a release: the setup is done,
/// and someone plays or a feed was named.
///
/// @param options the run's options
/// @param values the preference values, which say whether the setup is done
/// @return true when it may
[[nodiscard]] bool
may_check_for_release(const Options& options, const oa::platform::preferences::Values& values);

/// Writes one line for a finished check. Checking and idle say nothing.
///
/// @param release this build's release number
/// @param latest the check
void log_update_check(int64_t release, const update::CheckSnapshot& latest);

/// Returns the page an offer opens: the install page where the release is
/// installed by hand, the release's own page otherwise.
///
/// @param offer the offer
/// @return the address; empty when the feed names none
[[nodiscard]] std::string offer_page(const oa::data::engine_feed::Offer& offer);

/// What Settings' Updates is painted from.
struct UpdatePageFacts {
    update::Centre centre{};       ///< the update centre's one state
    update::CheckSnapshot check{}; ///< the check behind it
    /// This copy installs releases, so the page has its card, Download
    /// automatically and Install updates.
    bool card{};
    bool pictured{};           ///< the state is made up for a picture, with no check behind it
    bool testing{};            ///< the run reads the testing channel
    std::string header_note{}; ///< what the window's header says of a download; empty for none
    /// Tells whether the game that is running carries out an action. Null
    /// carries out every one.
    bool (*acts)(update::Act action){};

    /// Tells whether the card offers an action.
    ///
    /// @param action the action
    /// @return true when the game that is running carries it out
    [[nodiscard]] bool carries_out(update::Act action) const {
        return acts == nullptr || acts(action);
    }
};

/// Paints Settings' Updates: the card, the check's line and the badge beside
/// the section's name. The check is the one the dialog shows, stored or not.
///
/// @param[in,out] dialog the dialog
/// @param facts what the page says
/// @return true when the dialog shows something else than before
bool paint_update_page(oa::ui::engine_settings::Dialog& dialog, const UpdatePageFacts& facts);

} // namespace oa::app
