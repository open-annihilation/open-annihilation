// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/game_files/demo_installer.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/game_files.hpp"

#include <array>
#include <cstddef>

namespace oa::app::content {

/// The built-in catalogue and demo releases for both startup screens.
/// Window checks supply their own signed registry and clock.
struct DemoSource {
    /// Resolves the shipped catalogue beside the program.
    /// @return the built-in source, with an empty folder if the location is unknown
    [[nodiscard]] static DemoSource shipped();

    fs::path builtin_folder{};
    std::string registry{"coreprime"};
    Clock clock{};
    /// Each game's demo, by its GameId.
    std::array<DemoRelease, oa::platform::game_count> releases{demo_1997, kingdoms_demo};

    /// Returns a game's demo.
    /// @param game the game
    /// @return its release
    [[nodiscard]] const DemoRelease& release(oa::platform::GameId game) const {
        return releases[static_cast<std::size_t>(game)];
    }
};

/// A demo offered before the game starts. Only the signed catalogue can name
/// the download, and only the chosen release can supply the installed archive.
class DemoDownload {
  public:

    /// Watches one built-in registry on the started service.
    ///
    /// @param service the catalogue service, which must outlive this object
    /// @param options the cache folder and network settings for the worker
    /// @param player the player's folder that holds Games
    /// @param preferences the preferences file for the registry's install ID
    /// @param release the demo the screen offers
    /// @param registry the built-in registry id
    DemoDownload(
        Service& service,
        DownloadsOptions options,
        fs::path player,
        fs::path preferences,
        DemoRelease release,
        std::string registry = "coreprime"
    );

    DemoDownload(const DemoDownload&) = delete;
    DemoDownload& operator=(const DemoDownload&) = delete;

    /// Starts or resumes the offered download at the player's request.
    /// @param language the menu language tag
    void start(std::string_view language);

    /// Stops a download, keeping the part for the next attempt.
    void cancel();

    /// Reads changes from the catalogue and worker on the main thread.
    /// @return true when the screen needs a new frame
    bool poll();

    /// Updates the Game files choices and fills the summary after the archive check.
    /// @param[in,out] model the Game files screen
    /// @return true when the screen changed
    bool update(ui::game_files::Model& model);

    /// Tells whether the release can be requested.
    /// @return true for an available installer with downloads enabled
    [[nodiscard]] bool offered() const { return target_.has_value() && !item_; }

    /// Tells whether a download is in progress.
    /// @return true until the download ends
    [[nodiscard]] bool downloading() const { return item_.has_value(); }

    /// Tells whether the screen must keep polling the worker.
    /// @return true during a catalogue refresh or download
    [[nodiscard]] bool busy() const { return refreshing_ || downloading(); }

    /// Returns the message to show alongside the local choices or during a download.
    /// @return the message in the menu language
    [[nodiscard]] const std::string& status() const { return status_; }

    /// Returns the latest transfer, including verification and failure details.
    /// @return the last state read by poll, initially waiting
    [[nodiscard]] const DownloadView& transfer() const { return transfer_; }

    /// Returns the checked installation.
    /// @return the demo folder, empty until ready
    [[nodiscard]] const fs::path& installed() const { return installed_; }

  private:

    Service& service_;
    DownloadsOptions options_;
    fs::path player_;
    fs::path preferences_;
    DemoRelease release_;
    std::string registry_;
    uint64_t generation_{};
    uint64_t progress_{};
    bool refreshing_{};
    bool start_failed_{};
    std::optional<DownloadTarget> target_;
    std::optional<uint64_t> item_;
    DownloadView transfer_{};
    std::string status_;
    fs::path installed_;
    std::unique_ptr<Downloads> queue_; ///< joins before the worker's inputs are destroyed
};

} // namespace oa::app::content
