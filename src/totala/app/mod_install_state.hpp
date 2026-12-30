// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mod packages a run installs (Runtime::ModInstallState): what the shared
// install (PackageSession) asks of this game, the prompt over the main menu
// that asks and tells, a question screen of the OA layer (QuestionScreen,
// oa_layer.hpp), and what the Library's queue says of the mods the player
// chose there, which runtime_mod_install.cpp drives.
#pragma once

#include "oa/app/content/library.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/shell/package_session.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {
class QuestionScreen;
} // namespace oa::ui::oa_layer

namespace oa::app {

using oa::ui::oa_layer::QuestionScreen;

struct Runtime::ModInstallState final : PackageHost, PackageSession {
    /// Starts with nothing to install.
    ///
    /// @param owner the runtime, which outlives the state
    explicit ModInstallState(Runtime& owner)
        : PackageSession(static_cast<PackageHost&>(*this)), run(owner) {}

    Runtime& run; ///< the run whose packages these are
    /// The prompt over the main menu: its screen on the OA layer, or waiting
    /// for it; null while none shows.
    QuestionScreen* prompt{};
    /// Frames in a row the main menu has shown as itself.
    uint32_t settled_frames{};
    /// --check-mod-install shows the prompts although nobody watches the run.
    /// Without it, a run nobody watches takes only a catalogue language pack,
    /// a mod chosen in the Library while the Library is the top screen, and a
    /// catalogue map pack while the map browser is the top screen or GET MAP
    /// shows over the battle room (get_map_shows), and a catalogue mutator
    /// while GET MUTATORS shows there (get_mutators_shows).
    bool check_shows_prompts{};
    /// Prompts this run has shown.
    uint32_t prompts_shown{};
    /// A catalogue map pack whose plan asks, put back until the main menu
    /// settles, so it is not opened again on every frame off the menu.
    std::filesystem::path catalogue_question{};
    /// The package is a mod the player chose in the Library: an oamod
    /// package whose origin is a catalogue. Its registry decides what it
    /// asks; while the Library shows, its questions show over the Library at
    /// once, and its progress, outcome and refusals show in the Library's
    /// queue instead of a prompt.
    bool chosen{};
    /// The chosen mod's registry is built in (Runtime::library_registry_built_in,
    /// asked once for the package): it asks nothing.
    bool from_built_in{};

    /// What the Library's queue says of one mod the player chose there,
    /// beyond what the download queue knows: why the installer refused it,
    /// or that its change waits for the player to leave the mod being played.
    struct LibraryNote {
        std::string registry{}; ///< its registry's id
        std::string key{};      ///< its key in that registry
        /// Why it was not installed, in the player's words; empty when it
        /// was installed.
        std::string problem{};
        /// The folder of Mods its change waits to act on until the player
        /// leaves the mod being played (package_install::pending_change_target);
        /// empty when nothing waits.
        std::string held_target{};
        /// The player cancelled the held update: the queue leaves that line
        /// out, and the catalogue's update is offered again.
        bool cancelled{};
    };

    /// The notes, one for each registry and key at most.
    std::vector<LibraryNote> library_notes{};
    /// Why the last ROLL BACK was refused, as the prompt the Library shows
    /// over itself; nothing once it was taken, or when it was not refused.
    std::optional<package_install::PackagePrompt> roll_back_refusal{};

    /// Tells whether GET MAP shows over the battle room: its line, with its
    /// button or the download's bar, on a joiner whose host plays a pack map
    /// this machine lacks at the host's release (runtime_get_map.cpp). A run
    /// nobody watches installs a catalogue map pack while it shows.
    ///
    /// @param runtime the runtime, whose OA layer holds GET MAP's screen
    ///     while the multiplayer screens show
    /// @return true while it shows
    [[nodiscard]] static bool get_map_shows(const Runtime& runtime);

    /// Tells whether GET MUTATORS shows over the battle room: the guest's
    /// block, whose line or button stands for a mutator of the host's list
    /// this machine lacks (runtime_get_mutators.cpp). A run nobody watches
    /// installs a catalogue mutator while it shows, as it does a map pack
    /// while GET MAP shows.
    ///
    /// @param runtime the runtime, whose OA layer holds the guest's block
    ///     while the multiplayer screens show
    /// @return true while it shows
    [[nodiscard]] static bool get_mutators_shows(const Runtime& runtime);

    /// Notes a chosen mod for the Library's queue, replacing the note of its
    /// registry and key, and has the Library build its model again.
    ///
    /// @param runtime the runtime, whose Library shows the note
    /// @param note the note; one with no problem, nothing held and not
    ///     cancelled is dropped
    void note_for_library(Runtime& runtime, LibraryNote note);

    /// Shows why the last ROLL BACK was refused (roll_back_refusal) in a
    /// prompt over the screen that asked, at once, while no other prompt
    /// shows and no package is being installed; the screen stays open under
    /// it. Nothing when it was not refused.
    void tell_roll_back_refusal();

    /// The entry the Library removes or rolls back while the change waits for
    /// files another program holds; nothing otherwise.
    std::optional<oa::ui::library::PackageChange> change_shown{};
    /// The result of a waiting Uninstall, also needed when the game closes.
    std::shared_ptr<content::LibraryRemoval> removal{};
    /// Makes the Library's Uninstall and Roll back.
    package_install::ChangeWorker library_change{};

    /// Notes that the Library's change waits, for its entry to say so.
    ///
    /// @param entry the entry
    /// @param removes it is uninstalled; false rolls it back
    void wait_for_change(const oa::ui::library::EntryId& entry, bool removes);

    /// Tells of the Library's change once it has ended.
    void pump_library_change();

    /// Stops a waiting change and forgets a package removed as the game closed.
    void leave_library_change() noexcept;

    /// A screen asked for the prompt that comes next: it shows over that
    /// screen at once (OaLayer::push).
    bool over_screen{};

    // -- What the shared install asks (PackageHost)
    /// Shows a prompt over the main menu or the screen that asked.
    void show_prompt(oa::ui::engine_settings::Prompt made) override;
    /// Changes the prompt that shows.
    void update_prompt(oa::ui::engine_settings::Prompt made) override;
    /// Closes the prompt.
    void hide_prompt() override;
    /// Adds to the prompt that shows why its action failed.
    void fail_prompt(std::string why) override;
    /// Sounds the prompt's button.
    void sound_close() override;
    /// Returns the folder of the installed packages.
    [[nodiscard]] std::filesystem::path packages_folder() const override;
    /// Returns the id the packages name this game by.
    [[nodiscard]] std::string_view game_id() const override;
    /// Returns how packages of a kind are read and installed.
    [[nodiscard]] package_install::PackageOptions
    options_for(const package_install::PackageKind& kind) const override;
    /// Tells whether the game plays what the folder holds.
    [[nodiscard]] bool plays(
        const package_install::PackageKind& kind, const std::filesystem::path& folder
    ) const override;
    /// Tells whether PLAY NOW is offered for the kind.
    [[nodiscard]] bool offers_play(const package_install::PackageKind& kind) const override;
    /// Reads again what the installed package changed.
    void
    changed(const package_install::PackageKind& kind, const std::filesystem::path& folder) override;
    /// Opens the folder in the system's file manager.
    FolderOpening show_folder(const std::filesystem::path& folder) override;
    /// Starts the game again on the mod in the folder; returns why it cannot.
    std::string play(const std::filesystem::path& folder) override;
    /// Starts the game again so that the waiting change is made.
    bool restart() override;
    /// Returns the date an install's record holds; one and the same under a fixed clock.
    [[nodiscard]] std::string install_date() const override;
    /// A chosen mod is told in the Library's queue while the Library shows.
    [[nodiscard]] bool told_elsewhere() const override;
    /// A chosen mod asks only what its registry must.
    [[nodiscard]] PlanDecision decide(
        const package_install::PackageKind& kind,
        const package_install::InstallPlan& plan,
        const package_install::Incoming& incoming
    ) const override;
    /// A chosen mod's change to the mod played waits until the player leaves it.
    [[nodiscard]] bool holds_changes() const override;
    /// Notes the change that waits for a chosen mod.
    void held(const std::string& target) override;
    /// Notes for the Library what became of a chosen mod.
    void reported(package_install::OutcomeResult result, const std::string& reason) override;
    /// Lets go of what a chosen mod had asked for.
    void finished() override;
};

} // namespace oa::app
