// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's changes to the player's packages that may have to wait for
// files another program holds: a package that arrived, an Uninstall and a
// Roll back. Each runs on a ChangeWorker, and the game asks once a frame
// whether it has ended.
#pragma once

#include "oa/app/content/library.hpp"
#include "oa/app/package_install/change_worker.hpp"
#include "oa/app/package_install/inbox.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::content {

/// Installs the packages waiting in the inbox, one after another. A download
/// that would replace a copy from somewhere else, or one no older, is
/// refused: nothing here can ask.
class PackageArrivals {
  public:

    /// The waits and the hooks of each install that starts.
    package_install::ChangeOptions timing{};

    /// Starts with nothing to install.
    PackageArrivals() = default;

    /// Gives up an install that still waits. Its package goes back to the
    /// inbox, for the next run of the game to take.
    ~PackageArrivals();

    PackageArrivals(const PackageArrivals&) = delete;
    PackageArrivals& operator=(const PackageArrivals&) = delete;

    /// Takes in an install that has ended, then installs the packages that
    /// wait, until there is none left or one must wait for its files.
    ///
    /// @param user_folder the player's folder
    /// @param game the profile game, empty for the installer's default
    /// @param game_folder where to look for the game's expansions
    /// @param from only the packages from there; every one when it is absent
    /// @param[in,out] arrived gains the kind of each package installed, null for no list
    /// @return the problems of packages that were not installed, a line each
    std::string install(
        const std::filesystem::path& user_folder,
        std::string_view game,
        const std::filesystem::path& game_folder,
        std::optional<package_install::OriginKind> from,
        std::vector<const package_install::PackageKind*>* arrived
    );

    /// Tells whether an install waits for files another program holds.
    ///
    /// @return true until `install` has taken in how it ended
    [[nodiscard]] bool busy() const noexcept { return worker_.busy(); }

    /// Tells whether an install that waited has ended, for `install` to take in.
    ///
    /// @return true once it has
    [[nodiscard]] bool ended() const noexcept { return worker_.ended(); }

    /// Returns what the package that waits replaces or adds, as the
    /// catalogue names it.
    ///
    /// @return its kind and its key there; nothing while none waits
    [[nodiscard]] std::optional<ui::library::EntryId> waiting() const;

  private:

    /// One package's install, which the worker and the game share.
    struct Job;

    std::shared_ptr<Job> job_{};
    package_install::ChangeWorker worker_{}; ///< last, so that it ends before what it uses goes
};

/// An Uninstall, from the button until the game has heard how it ended.
struct PackageRemoval {
    ui::library::EntryId entry{};           ///< the entry
    std::filesystem::path folder{};         ///< its folder
    std::string game{};                     ///< the id of the game the Library shows
    std::shared_ptr<LibraryRemoval> done{}; ///< what it did, once `worker` has ended
    package_install::ChangeWorker worker{}; ///< makes it
};

/// Takes in an Uninstall that act_on_library_package left waiting: deletes
/// the choices that named the package once it is gone.
///
/// @param[in,out] removal the removal
/// @param[in,out] played_mod the mod folder in use, cleared when it is the one removed
/// @param remembered the preferences, as act_on_library_package takes them
/// @return what it did; `waiting` while it has not ended
[[nodiscard]] LibraryActionResult end_library_removal(
    PackageRemoval& removal,
    std::filesystem::path& played_mod,
    oa::platform::preferences::Values* remembered
);

/// Restores a graphics pack or an inactive mod after confirmation.
///
/// @param worker makes the change; one it is making already is a failure
/// @param user_folder the player's folder
/// @param game_folder where the game's files are
/// @param inputs the game currently shown
/// @param row the installed copy and kept version the question named
/// @param text the Library's language
/// @param done told once it has ended, before this returns when nothing
///     holds the files: a notice on failure, nothing on success
void roll_back_library_package(
    package_install::ChangeWorker& worker,
    const std::filesystem::path& user_folder,
    const std::filesystem::path& game_folder,
    const ui::library::Inputs& inputs,
    const ui::library::Installed& row,
    const ui::library::TextHooks& text,
    std::function<void(std::optional<ui::kit::Question>)> done
);

/// Keeps a package's row as it showed before its change began. Halfway
/// through, its folder has another name for a moment, and a list read then
/// lacks it.
///
/// @param[in,out] inputs the Library's lists, just read
/// @param shown the lists that show now
/// @param kind the package's kind
/// @param key its key
void keep_changing_row(
    ui::library::Inputs& inputs,
    const ui::library::Inputs& shown,
    ui::library::Kind kind,
    std::string_view key
);

} // namespace oa::app::content
