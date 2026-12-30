// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms steps of Game files, shared by the window and the input checks.
#pragma once

#include "oa/app/game_files/game_files_import.hpp"
#include "oa/ui/game_files.hpp"

#include <list>

namespace oa::app::game_files {

/// Returns the bytes free on the volume of a folder, or of its nearest existing parent.
///
/// @param hooks the platform's hooks
/// @param folder the folder
/// @return the bytes free; nothing when they cannot be read
[[nodiscard]] std::optional<uint64_t> free_space_at(const GameFilesHooks& hooks, fs::path folder);

/// Drives the folder chooser, optional parts and checked copy. Only the owning
/// thread changes the model. The worker keeps the pick alive until publication.
class KingdomsScreen {
    using Model = oa::ui::game_files::Model;
    using Outcome = oa::ui::game_files::Outcome;
    using Step = oa::ui::game_files::Step;
    using Problem = oa::ui::game_files::Problem;

  public:

    /// The desktop search, replaced with a fixture by the checks.
    using Search = std::vector<LocatedInstall> (*)();

    /// A null selection leaves the ordinary Total Annihilation screen in charge.
    KingdomsScreen(
        Model& model,
        LocatedInstall* selection,
        const fs::path& destination,
        const GameFilesHooks& hooks,
        const DemoRelease& demo = kingdoms_demo,
        const oa::platform::HashedFile& module = kingdoms_mac_module,
        const KingdomsReleaseMarks& marks = {}
    );
    /// Waits for all workers before releasing their sources.
    ~KingdomsScreen();
    KingdomsScreen(const KingdomsScreen&) = delete;
    KingdomsScreen& operator=(const KingdomsScreen&) = delete;

    /// Opens this screen for Kingdoms only.
    [[nodiscard]] bool open(Search search = locate_game_folders_here);
    /// The desktop uses the system dialog where a device supplies a picker.
    [[nodiscard]] bool system_picker() const;
    /// Opens the desktop file or folder dialog and takes its answer.
    [[nodiscard]] Outcome pick_on_desktop(PickKind kind, SDL_Window* window, FolderDialog& dialog);
    /// Takes the picker's answer and returns any command for the window.
    [[nodiscard]] Outcome picked(
        FolderPick result,
        const fs::path& folder,
        const std::string& error,
        PickKind kind = PickKind::game_folder,
        decltype(open_kingdoms_mac_source)& open_package = open_kingdoms_mac_source
    );
    /// Applies a kit command and returns any remaining action for the window.
    [[nodiscard]] Outcome handle(Outcome outcome);
    /// Tells whether the current pick is being checked or copied.
    [[nodiscard]] bool busy() const;
    /// Includes abandoned checks whose picker access still needs releasing.
    ///
    /// @return whether the window must keep polling
    [[nodiscard]] bool needs_poll() const;
    /// Takes completed work once, returning whether the window needs repainting.
    [[nodiscard]] bool poll();
    /// Number of picker sources held.
    [[nodiscard]] std::size_t held() const;

  private:

    /// Enters a new step with the sheet closed and the list at the top.
    void step(Step next);
    /// Shows the reason a folder cannot be used and any detail.
    void problem(Problem reason, std::string message);
    /// Gives the platform back the selected folder.
    void release();
    /// Totals the selected parts and checks the destination volume.
    void update_space();
    /// Starts a worker to copy and validate the selected files.
    void copy();
    /// Checks the published folder before offering Play.
    void ready();
    /// Lists both games or offers the single playable folder directly.
    void offer_installs(Search search);
    /// Fills Ready to copy from a report, or shows why the folder cannot be used.
    [[nodiscard]] Outcome offer_copy(const fs::path& folder, const KingdomsReport& report);
    /// Hashes and opens a disk image or application on the worker.
    ///
    /// @param open_package the reader for the chosen package
    void start_package_check(decltype(open_kingdoms_mac_source)& open_package);
    /// Ends the picker's access to a path once no pick or check holds it.
    ///
    /// The same item chosen twice shares one access, so only its last holder ends it.
    ///
    /// @param path a pick that was let go
    void end_access(const fs::path& path);
    /// Releases abandoned picks on the screen thread after their readers close.
    ///
    /// @param wait join even unfinished checks when closing the screen
    void reap_checks(bool wait);

    Model& model;
    LocatedInstall* selection_;
    fs::path destination_;
    GameFilesHooks hooks_;
    PickKind picked_kind_{PickKind::game_folder};
    DemoRelease demo_;
    oa::platform::HashedFile module_;
    KingdomsReleaseMarks marks_;
    std::unique_ptr<ContentSource> mac_source_;
    DemoSetup setup_{};
    std::vector<LocatedInstall> installs_{};
    fs::path source_{};
    KingdomsSwitches switches_{};
    oa::base::threads::Thread thread_{};
    std::atomic<bool> finished_{};
    std::string error_{};
    /// What the worker is doing. The screen thread is the only one that changes it.
    enum class Worker : uint8_t { idle, checking, copying };
    Worker worker_{Worker::idle};
    /// open() succeeded, so this screen, not Total Annihilation's, is in charge.
    bool opened_{};
    KingdomsBuild recognised_{KingdomsBuild::none};
    struct PackageCheck;
    // A live check keeps a stable address. Only the last can be the current pick.
    std::list<PackageCheck> checks_;
};

} // namespace oa::app::game_files
