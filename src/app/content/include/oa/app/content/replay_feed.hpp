// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Core Prime's replay list and file queue, one per Library. The host's
// callbacks run on the main thread. Workers take only a request's values.
#pragma once

#include "oa/app/content/service.hpp"
#include "oa/data/replays/feed.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app::content {

/// What a game supplies for a press or a frame of the Library.
struct ReplayAccess {
    data::replays::ReplayGame game{};
    std::string origin{}; ///< empty uses the public service
    std::filesystem::path recordings{};
    std::string language{};
    bool open{}; ///< the Library is still open
    /// Returns the catalogue for download addresses and package changes, or none.
    std::function<std::shared_ptr<const Snapshot>()> snapshot{};
    /// Reads the installation id under the player's download settings.
    std::function<std::optional<std::string>(std::string_view)> install{};
    /// Asks the shelf to list a newly saved file.
    std::function<void()> scan{};
    /// Plays the file below Recordings, offering missing packages first.
    std::function<
        void(const std::string&, const std::filesystem::path&, const data::replays::Replay&)>
        watch{};
    /// Identifies installed content. Empty when Watch alone checks it.
    std::function<std::string()> stamp{};
    /// Lists missing packages for the card. Empty when Watch alone checks them.
    std::function<std::vector<data::replays::ContentGap>(const data::replays::Replay&)> gaps{};
    /// Checks the downloaded recording before saving it. Null trusts its digest alone.
    bool (*recognised)(std::span<const uint8_t>){};
};

struct CorePrimeShelf;

/// Stops and joins both workers before freeing the shelf.
///
/// @param shelf the list and its queue, or null
void destroy_core_prime_shelf(CorePrimeShelf* shelf) noexcept;

/// Keeps the Library's replay pages and downloads between visits.
struct ReplayFeed {
    ui::oa_layer::LibraryHost& screen;
    std::unique_ptr<CorePrimeShelf, void (*)(CorePrimeShelf*) noexcept> core_prime{
        nullptr, destroy_core_prime_shelf
    };

    /// Returns the list, making it on first use.
    ///
    /// @return the list
    CorePrimeShelf& core_prime_shelf();

    /// Applies finished reads and asks for visible rows and their details.
    ///
    /// @param source the game and its settings
    void pump(const ReplayAccess& source);

    /// Copies the online rows and download progress into the Library.
    ///
    /// @param[out] inputs the Library's replay inputs
    void publish(ui::library::ReplayInputs& inputs);

    /// Shows a shared replay, even one absent from the public pages.
    ///
    /// @param source the game and its settings
    /// @param id the replay's id
    void open(const ReplayAccess& source, const std::string& id);

    /// Fetches one file or cancels its pending challenge or wait.
    ///
    /// @param source the game and its settings
    /// @param id the replay's id
    /// @param watch true to play the saved file
    void download(const ReplayAccess& source, const std::string& id, bool watch);

    /// Stops the wait for the current file, keeping others in the queue.
    void cancel_download();

    /// Looks for a local battle which the service may have recorded.
    ///
    /// @param source the game and its settings
    /// @param[in,out] shelf the list
    /// @param[in,out] changed set when the card changes
    void sync_battle(const ReplayAccess& source, CorePrimeShelf& shelf, bool& changed);
};

} // namespace oa::app::content
