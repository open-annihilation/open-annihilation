// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One package at a time, from the file the player opened to what came of it:
// brought where the game can read it, opened, planned, asked about, unpacked a
// budget a frame, checked, put in place or left for the run's end, and told.
// The sequence is the same in both games. A game's PackageHost shows the
// prompts and says what the change means to the game that runs. Which package
// is taken from the inbox, and when, stays the game's choice.
#pragma once

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/change_worker.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/ui/engine_settings/prompt.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Window;

namespace oa::app {

/// What a game does with a plan that asks.
struct PlanDecision {
    /// Made with no question; nothing asks.
    std::optional<package_install::PlannedChange> change{};
    /// Asked in place of the kind's own question, or told with a refusal.
    std::optional<package_install::PackagePrompt> prompt{};
    /// Why the package is refused, in the player's words; empty to go on.
    std::string refusal{};
};

/// What an install asks of the game that runs. The members with a body are
/// choices only one of the games makes.
class PackageHost {
  public:

    PackageHost() = default;
    PackageHost(const PackageHost&) = delete;
    PackageHost& operator=(const PackageHost&) = delete;

    /// Shows a new prompt, in the one that shows or in a new one.
    ///
    /// @param prompt the prompt; its answers go to PackageSession::answer
    virtual void show_prompt(oa::ui::engine_settings::Prompt prompt) = 0;

    /// Shows the same prompt with what it says now, such as the progress.
    ///
    /// @param prompt the prompt
    virtual void update_prompt(oa::ui::engine_settings::Prompt prompt) = 0;

    /// Takes the prompt off the screen. Its leaving sets nothing aside.
    virtual void hide_prompt() = 0;

    /// Tells in the prompt that shows why its button did nothing.
    ///
    /// @param why the reason, looked up; empty to take the last one away
    virtual void fail_prompt(std::string why) = 0;

    /// Sounds the button that closes the prompt; the prompt's own by default.
    virtual void sound_close() {}

    /// Returns the player's folder, which holds each kind's root folder.
    ///
    /// @return the folder
    [[nodiscard]] virtual std::filesystem::path packages_folder() const = 0;

    /// Returns the id of the game that runs, whose expansions are taken.
    ///
    /// @return the id
    [[nodiscard]] virtual std::string_view game_id() const = 0;

    /// Returns how a kind's manifest is resolved in this run.
    ///
    /// @param kind the package's kind
    /// @return the options
    [[nodiscard]] virtual package_install::PackageOptions
    options_for(const package_install::PackageKind& kind) const = 0;

    /// Tells whether the game plays a folder now, so that a change to it
    /// waits for the run to end.
    ///
    /// @param kind the package's kind
    /// @param folder the folder the change acts on
    /// @return true when it does
    [[nodiscard]] virtual bool
    plays(const package_install::PackageKind& kind, const std::filesystem::path& folder) const = 0;

    /// Tells whether PLAY NOW is offered for a package of this kind.
    ///
    /// @param kind the package's kind
    /// @return true when it is
    [[nodiscard]] virtual bool offers_play(const package_install::PackageKind& kind) const = 0;

    /// Takes in what a change put in place.
    ///
    /// @param kind the package's kind
    /// @param folder the folder
    virtual void
    changed(const package_install::PackageKind& kind, const std::filesystem::path& folder) = 0;

    /// Shows a folder in the system's file manager (OPEN FOLDER).
    ///
    /// @param folder the folder
    /// @return what came of it
    virtual FolderOpening show_folder(const std::filesystem::path& folder) = 0;

    /// Switches the game to a mod just installed (PLAY NOW).
    ///
    /// @param folder the mod's folder
    /// @return why it cannot be played, looked up; empty once the run ends for it
    virtual std::string play(const std::filesystem::path& folder) = 0;

    /// Ends the run and starts it again, for the change that waits.
    ///
    /// @return false when this run cannot be started again
    virtual bool restart() = 0;

    /// Returns the date an origin record keeps.
    ///
    /// @return today's date by default
    [[nodiscard]] virtual std::string install_date() const;

    /// Tells whether a screen of the game tells the install, so that it
    /// shows no progress and no outcome of its own.
    ///
    /// @return true while one does
    [[nodiscard]] virtual bool told_elsewhere() const { return false; }

    /// Decides what a plan that asks does; the kind's question by default.
    ///
    /// @param kind the package's kind
    /// @param plan the plan
    /// @param incoming what the package installs, with its origin
    /// @return the decision
    [[nodiscard]] virtual PlanDecision decide(
        const package_install::PackageKind& kind,
        const package_install::InstallPlan& plan,
        const package_install::Incoming& incoming
    ) const;

    /// Tells whether a change to what the game plays is held until the
    /// player leaves it, rather than ending the run.
    ///
    /// @return false by default
    [[nodiscard]] virtual bool holds_changes() const { return false; }

    /// Takes note of a change that is held.
    ///
    /// @param target the folder in the kind's root it acts on
    virtual void held(const std::string& target);

    /// Takes note of what became of the package.
    ///
    /// @param result what became of it
    /// @param reason why it was refused or failed; empty otherwise
    virtual void reported(package_install::OutcomeResult result, const std::string& reason);

    /// Takes note that the session is done with the package.
    virtual void finished() {}

  protected:

    ~PackageHost() = default;
};

/// Writes a line about an install to standard error, which the log keeps.
///
/// @param line the line
void log_package_install(std::string_view line);

/// The install of the package taken from the inbox.
class PackageSession {
  public:

    /// Where the install of the package taken is.
    enum class Stage : uint8_t {
        idle,      ///< no package is being installed
        asking,    ///< its question shows
        unpacking, ///< its files are unpacked, the progress shown
        telling,   ///< what came of it shows
    };

    Stage stage{Stage::idle};
    /// What the prompt's buttons answer, left to right.
    std::vector<package_install::Answer> answers{};
    /// The unpacking while it runs, and until its change is put in place.
    std::unique_ptr<package_install::Unpacking> unpacking{};
    /// The folders to delete, a step whenever the game has the time.
    package_install::Discarder discarder{};
    /// Puts the unpacked files in place.
    package_install::ChangeWorker changer{};

    /// Starts with the folders an earlier run left to delete.
    ///
    /// @param host the game, which outlives the session
    explicit PackageSession(PackageHost& host);

    /// Stops an unpacking or a change under way and gives back the platform's
    /// copy. A package whose change is given up waits in the inbox again.
    ~PackageSession();

    PackageSession(const PackageSession&) = delete;
    PackageSession& operator=(const PackageSession&) = delete;

    /// Opens a package taken from the inbox and goes as far as its question,
    /// its unpacking or its refusal.
    ///
    /// @param opened the package and where it came from
    /// @param quietly nothing shows; a package that must ask goes back to the inbox
    /// @return false when it went back
    bool begin(const package_install::OpenedPackage& opened, bool quietly = false);

    /// Tells whether the change waits for files another program holds.
    ///
    /// @return true until the change has ended and been told
    [[nodiscard]] bool changing() const noexcept { return changer.busy(); }

    /// Goes on with an unpacking: a frame's worth of it, or the change.
    ///
    /// @param watched the progress is drawn; otherwise it is unpacked whole
    /// @return true while a package was being unpacked, so nothing else starts
    bool advance(bool watched);

    /// Takes the answer of the prompt's button.
    ///
    /// @param button the button, from 0
    void answer(int32_t button);

    /// Tells what a change that waited for the last run did.
    ///
    /// @return true when one had waited
    bool tell_waited_change();

    /// Shows a prompt of the game's own that only tells.
    ///
    /// @param made the prompt
    void tell(package_install::PackagePrompt made);

    /// Takes in that the prompt left for a reason of its screen's: a package
    /// asked about waits in the inbox again and a telling ends. An unpacking
    /// goes on.
    void set_aside();

    /// Takes the files a second start handed over, looking once a second,
    /// and brings the window forward when there were any.
    ///
    /// @param window the game's window; null brings none
    void poll_handed_files(SDL_Window* window);

    /// Takes them at once.
    ///
    /// @param window the game's window; null brings none
    static void take_handed_files(SDL_Window* window);

    /// Returns where the package being installed came from.
    ///
    /// @return the origin
    [[nodiscard]] const package_install::Origin& origin() const noexcept { return origin_; }

    /// Returns the file name the texts give the package being installed.
    ///
    /// @return the name
    [[nodiscard]] const std::string& package_name() const noexcept { return name_; }

  private:

    /// Shows a prompt and keeps what its buttons mean.
    ///
    /// @param made the prompt
    void show(package_install::PackagePrompt made);

    /// Changes the prompt that shows and what its buttons mean.
    ///
    /// @param made the prompt
    void update(package_install::PackagePrompt made);

    /// Ends an install that shows nothing.
    ///
    /// @return true when nothing more is told
    [[nodiscard]] bool finish_untold();

    /// Tells the download queue and the game what became of the package.
    ///
    /// @param result what became of it
    /// @param reason why it was refused or failed; empty otherwise
    /// @param lines the diagnostics, the first of which ends a reason that
    ///     ends in a colon
    void report(
        package_install::OutcomeResult result,
        std::string reason = {},
        const std::vector<std::string>& lines = {}
    );

    /// Logs, reports and tells why the package was not installed, and is done
    /// with it.
    ///
    /// @param problem why
    /// @param change_failed a change was tried and undone
    void refuse(const package_install::Problem& problem, bool change_failed = false);

    /// Refuses a file that is no package of this game's.
    ///
    /// @param name the file's name
    void refuse_unknown(const std::string& name);

    /// Copies an expansion, whose files are the built-in table's: it is told
    /// once it is in place, and is not asked about first.
    void install_expansion();

    /// Starts unpacking into the folder the plan or the player chose.
    ///
    /// @param change the folder, the change and what the folder must still hold
    void start(package_install::PlannedChange change);

    /// Checks the files once they are unpacked whole. What the game plays is then
    /// left for the end of the run; anything else is put in place on the next
    /// frame, once the prompt says so.
    void check_unpacked();

    /// Leaves the change for the end of the run, when the archives it replaces
    /// are closed. The root folder stays locked until then.
    void leave_for_restart();

    /// Makes the change now. It goes on behind the prompt while another
    /// program holds the files.
    void put_in_place();

    /// Tells what came of the change.
    ///
    /// @param result what it did
    void tell_placed(const package_install::ChangeResult& result);

    /// Drops the staged files; nothing was changed.
    void drop_unpacking();

    /// Tells of an install. The Library's row shows a catalogue's, so only a
    /// file the player opened is told.
    ///
    /// @param made the prompt
    void tell_installed(package_install::PackagePrompt made);

    /// Ends the package the player cancelled; nothing is changed.
    ///
    /// @param what the log's words for it
    void cancel(std::string_view what);

    /// Lets go of the platform's own copy of the file, where it made one.
    void release_copy();

    /// Is done with the package: what shows of it stays.
    void finish();

    PackageHost& host_;
    package_install::OpenedPackage source_{}; ///< the package as it was opened
    package_install::Origin origin_{};
    /// The path the game reads; the platform's own copy where it made one.
    std::filesystem::path readable_{};
    std::string name_{}; ///< the file's name, which the texts give
    const package_install::PackageKind* kind_{};
    std::optional<package_install::Package> package_{}; ///< read and checked
    package_install::Incoming incoming_{};
    package_install::InstallPlan plan_{};
    package_install::PlannedChange change_{}; ///< the change the answer picked
    std::filesystem::path root_{};            ///< the kind's root folder
    std::filesystem::path folder_{};          ///< the folder OPEN FOLDER and PLAY NOW use
    uint64_t next_handoff_ms_{};
    bool played_{};  ///< the change acts on what the game plays
    bool placing_{}; ///< unpacked and checked: the next frame makes the change
    bool quiet_{};   ///< nothing shows
    std::shared_ptr<package_install::ChangeResult> result_{}; ///< what the change under way did
};

} // namespace oa::app
