// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms steps of Game files, shared by the window and the input checks.
#pragma once

#include "oa/app/game_files_import.hpp"
#include "oa/ui/game_files.hpp"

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
        const oa::platform::HashedFile& module = kingdoms_mac_module
    );
    /// Waits for the worker before releasing the selected folder.
    ~KingdomsScreen();
    KingdomsScreen(const KingdomsScreen&) = delete;
    KingdomsScreen& operator=(const KingdomsScreen&) = delete;

    /// Opens this screen for Kingdoms only.
    [[nodiscard]] bool open(Search search = locate_game_folders_here);
    /// The desktop uses the system dialog where a device supplies a picker.
    [[nodiscard]] bool system_picker() const;
    /// Opens the desktop file or folder dialog and takes its answer.
    [[nodiscard]] Outcome
    pick_on_desktop(PickKind kind, SDL_Window* window, decltype(pick_folder_with_dialog)& dialog);
    /// Takes the picker's answer and returns any command for the window.
    [[nodiscard]] Outcome picked(
        FolderPick result,
        const fs::path& folder,
        const std::string& error,
        PickKind kind = PickKind::game_folder
    );
    /// Applies a kit command and returns any remaining action for the window.
    [[nodiscard]] Outcome handle(Outcome outcome);
    /// The window must poll until the worker's result is shown.
    [[nodiscard]] bool busy() const;
    /// Takes a completed copy once, returning whether the window needs repainting.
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

    Model& model;
    LocatedInstall* selection_;
    fs::path destination_;
    GameFilesHooks hooks_;
    PickKind picked_kind_{PickKind::game_folder};
    DemoRelease demo_;
    oa::platform::HashedFile module_;
    std::unique_ptr<ContentSource> mac_source_;
    DemoSetup setup_{};
    std::vector<LocatedInstall> installs_{};
    fs::path source_{};
    KingdomsSwitches switches_{};
    oa::base::threads::Thread thread_{};
    std::atomic<bool> finished_{};
    std::string error_{};
};

} // namespace oa::app::game_files
