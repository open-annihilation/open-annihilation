// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the registries offer Kingdoms' Library: the registries and the
// download queue (oa::app::content::Session), made for Kingdoms, and when
// its rows must be read again. A download saved by an earlier run goes on
// at the main menu.
#pragma once

#include "oa/app/content/session.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/library/library.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace oa::kingdoms::app {

/// The registries and the downloads behind Kingdoms' Library.
///
/// Every method is for the main thread, and none waits on the network.
class LibraryOffers {
  public:

    /// Reads the registries, their cached lists and the saved downloads. A
    /// second call does nothing.
    ///
    /// @param user_folder the player's folder, which holds Registries.yaml
    /// @param data_folder the data folder the command line named; nothing for the player's own
    /// @param values the stored preferences
    /// @param developer_mode Developer mode is on
    /// @param attended a player can answer the registries at startup
    void start(
        const std::filesystem::path& user_folder,
        const std::optional<std::filesystem::path>& data_folder,
        const oa::platform::preferences::Values& values,
        bool developer_mode,
        bool attended
    );

    /// Tells whether start has run.
    [[nodiscard]] bool running() const noexcept { return session_ != nullptr; }

    /// Returns the folder downloaded packages are kept in; empty where there is none.
    [[nodiscard]] std::filesystem::path downloads_folder() const;

    /// Returns the registries and the queue. Only for offers that run.
    [[nodiscard]] oa::app::content::Session& session() noexcept { return *session_; }

    /// Adds what the registries offer to the installed packages' rows.
    ///
    /// @param[in,out] inputs the rows fill_library_packages filled
    /// @param user_folder the player's folder
    /// @param values the stored preferences
    void add_to(
        oa::ui::library::Inputs& inputs,
        const std::filesystem::path& user_folder,
        const oa::platform::preferences::Values& values
    );

    /// Passes a frame's facts on, and tells whether the rows changed.
    ///
    /// @param developer_mode Developer mode is on
    /// @param match_running a battle runs, so downloads wait
    /// @return true when a list or a download moved since add_to
    [[nodiscard]] bool tick(bool developer_mode, bool match_running);

    /// Tells whether a list or a package is still on its way.
    [[nodiscard]] bool busy() const;

    /// Returns the download that waits for the player to pass a registry's
    /// check.
    ///
    /// @return the download; nothing when none waits
    [[nodiscard]] std::optional<oa::app::content::DownloadView> challenged() const;

    /// What the Registries tab says of the last change it asked for, empty
    /// once a change was kept.
    std::string registries_notice{};

  private:

    std::unique_ptr<oa::app::content::Session> session_{};
    std::map<uint64_t, uint64_t> finished_scans_{}; ///< the reading each download ended at
    uint64_t readings_{};                           ///< how often add_to has run
    uint64_t lists_seen_{};                         ///< the lists' generation add_to showed
    uint64_t downloads_seen_{};                     ///< the queue's generation add_to showed
};

} // namespace oa::kingdoms::app
