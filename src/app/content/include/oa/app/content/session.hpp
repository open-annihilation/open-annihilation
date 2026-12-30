// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The registries and the download queue of the game that is running, kept
// together: what the queue downloaded goes to the installer's inbox, and what
// the installer reports of it goes back to the queue. Every game has one
// session, made with its own id, and calls tick each frame.
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/service.hpp"
#include "oa/platform/preferences.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app::content {

/// What a session is made with.
struct SessionOptions {
    /// The registries' folders, the player's settings and the game they list
    /// packages for. The queue keeps its files in the same data folder, and
    /// writes to the same log.
    ServiceOptions service{};
    std::string language{}; ///< the tag of the language the game shows
};

/// What a session is told each frame.
struct SessionFrame {
    bool developer_mode{};     ///< unsigned loopback registries may be fetched
    bool match_running{};      ///< downloads wait
    std::string_view language; ///< the tag of the language the game shows
};

/// Returns one registry's install ID, made and stored when there is none;
/// nothing while the player has downloads from it off.
using InstallIdSource = std::function<std::optional<std::string>(std::string_view registry)>;

/// Queues one package of the catalogues.
///
/// @param service the registries
/// @param downloads the queue
/// @param registry the registry id
/// @param key the package key
/// @param reason why the player asked
/// @param install_id asked only for a registry that needs an install ID
/// @param[out] why receives why it was refused; may be null
/// @return the queue's item, or nothing when it was refused
[[nodiscard]] std::optional<uint64_t> queue_package(
    const Service& service,
    Downloads& downloads,
    std::string_view registry,
    std::string_view key,
    DownloadReason reason,
    const InstallIdSource& install_id,
    std::string* why
);

/// Passes each registry's stored install ID to a queue. None is made.
///
/// @param service the registries
/// @param downloads the queue
/// @param values the preference values
void pass_install_ids(
    const Service& service, Downloads& downloads, const platform::preferences::Values& values
);

/// The registries, the queue and what joins them to the installer.
///
/// Every method is for the main thread. None waits on the network.
class Session {
  public:

    /// Reads the registries and the saved queue, and starts both workers.
    ///
    /// @param options the folders, the settings and the game
    /// @param values the preferences, which hold each registry's install ID
    Session(SessionOptions options, const platform::preferences::Values& values);

    /// Stops the queue's worker, then the registries'.
    ~Session();

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    /// Returns the registries.
    ///
    /// @return the service, which lives as long as the session
    [[nodiscard]] Service& service() noexcept;

    /// Returns the download queue.
    ///
    /// @return the queue, which lives as long as the session
    [[nodiscard]] Downloads& downloads() noexcept;

    /// Passes on what changed, gives the queue what the installer reported,
    /// and asks the registries again when a release is no longer offered.
    ///
    /// @param frame what the game is doing
    void tick(const SessionFrame& frame);

    /// Queues one package of the catalogues.
    ///
    /// @param registry the registry id
    /// @param key the package key
    /// @param reason why the player asked
    /// @param install_id asked only for a registry that needs an install ID
    /// @param[out] why receives why it was refused; may be null
    /// @return the queue's item, or nothing when it was refused
    [[nodiscard]] std::optional<uint64_t> queue(
        std::string_view registry,
        std::string_view key,
        DownloadReason reason,
        const InstallIdSource& install_id,
        std::string* why
    );

    /// Cancels the package's download that has not ended.
    ///
    /// @param registry the registry id
    /// @param key the package key
    void cancel(std::string_view registry, std::string_view key);

    /// Queues the package's failed or cancelled download again.
    ///
    /// @param registry the registry id
    /// @param key the package key
    void retry(std::string_view registry, std::string_view key);

    /// Passes each registry's stored install ID to the queue. None is made.
    ///
    /// @param values the preference values
    void pass_install_ids(const platform::preferences::Values& values);

  private:

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace oa::app::content
