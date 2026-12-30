// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Core Prime sign-in and sharing. A game supplies its Recordings folder and
// how to check its file or make a shareable archive from it.
#pragma once

#include "oa/data/replays/share.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::replay_shelf {

/// A recording prepared for sharing, or why it could not be prepared.
struct ShareFile {
    std::vector<uint8_t> bytes{};
    std::string error{};
};

/// The game's part of a share. The worker receives a copy.
struct ShareSource {
    platform::GameId game{};
    std::string origin{}; ///< empty uses Core Prime
    std::filesystem::path recordings{};
    /// Checks the actual bytes before sending a game's own recording: returns why the file cannot be
    /// shared, or nothing. Null refuses those files.
    std::string_view (*tkd_problem)(std::span<const uint8_t> bytes){};
    /// Makes an archive for Total Annihilation, checking its packets and
    /// stripping addresses. An empty span asks for a streaming export of
    /// a long recording. Null refuses this format.
    ShareFile (*archive)(
        const std::filesystem::path& file,
        const std::filesystem::path& recordings,
        std::span<const uint8_t> bytes,
        uint64_t limit
    ){};
};

struct CoreShareShelf;

/// Stops the worker, joins it, wipes the session and frees the shelf.
///
/// @param shelf the worker's state, or null when never used
void destroy_core_share_shelf(CoreShareShelf* shelf) noexcept;

/// One session for this game, kept in memory until sign-out or shutdown.
struct Sharing {
    /// A Share press waiting for sign-in to finish.
    std::optional<std::string> share_after_sign_in{};
    /// Refuse larger files before sending the form.
    uint64_t byte_limit{oa::data::replays::share_byte_limit};

    /// Returns the signed-in handle.
    ///
    /// @return empty when this player is signed out
    [[nodiscard]] std::string signed_handle() const;

    /// Copies sign-in and the last share onto the Replays inputs.
    ///
    /// @param[out] inputs the section's inputs
    void publish_account(oa::ui::library::ReplayInputs& inputs) const;

    /// Takes a finished sign-in or share and updates the screen.
    ///
    /// @param[in,out] host the Library host
    void pump_core_share(oa::ui::oa_layer::LibraryHost& host);

    /// Takes a sign-in, sign-out, share, cancel or open action.
    ///
    /// @param[in,out] host the Library host
    /// @param result what the screen asked for
    /// @param source the running game's files and service
    /// @return the replay to open by id, or empty when none
    [[nodiscard]] std::string take_share_action(
        oa::ui::oa_layer::LibraryHost& host,
        const oa::ui::library::ScreenResult& result,
        const ShareSource& source
    );

  private:

    /// Makes the worker's state on first use.
    ///
    /// @return the state
    CoreShareShelf& core_share_shelf();

    std::unique_ptr<CoreShareShelf, void (*)(CoreShareShelf*) noexcept> core_share_{
        nullptr, destroy_core_share_shelf
    };
};

} // namespace oa::ui::replay_shelf
