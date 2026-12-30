// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A run's way with a new release: the question at the main menu, the
// download, the ready prompt, the pill and the update centre, Settings'
// Updates, the receipt of an install, the way back to the kept version and the
// hand-off to oa-update. It is one implementation for both games.
// A game's own run, and the shell for a game it hosts (shell_updates.hpp),
// each give it the game it stands in as an UpdateGame.
#pragma once

#include "oa/app/update/schedule.hpp"

#include "oa/app/shell/start_options.hpp"
#include "oa/app/update/centre.hpp"
#include "oa/app/update/check.hpp"
#include "oa/app/update/ping.hpp"
#include "oa/app/update/receipt.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#if defined(OA_SELF_UPDATE) && OA_SELF_UPDATE
#include "oa/app/update/download.hpp"
#include "oa/app/update/route.hpp"
#endif

namespace oa::app {

/// The update question, named by its Skip button. Another question uses the
/// same word.
///
/// @param screen a screen of the layer, or null
/// @return true when it is the update question
[[nodiscard]] bool is_update_question(const oa::ui::oa_layer::LayerScreen* screen);

/// Gives an update screen the header Settings' window has: "OPEN
/// ANNIHILATION" in the header's first colour and a second word in its
/// second, looked up in the language shown, and a lead that says what the
/// screen is about when the second word does not.
///
/// @param[in,out] asked the screen's question
/// @param second the second word, already looked up and filled
/// @param lead the lead, already looked up; empty for none
void update_header(oa::ui::kit::Question& asked, std::string second, std::string lead = {});

/// Makes the window of an update's question or notice: it shows on any menu,
/// at the menu's own scale.
///
/// @param layer the layer it shows on
/// @param asked the question
/// @param host what its host does
/// @param main_menu the game's own name of its main menu
/// @return the window, to be shown or pushed
[[nodiscard]] std::unique_ptr<oa::ui::oa_layer::QuestionScreen> update_window(
    oa::ui::oa_layer::OaLayer& layer,
    oa::ui::kit::Question asked,
    oa::ui::oa_layer::QuestionScreen::Host host,
    oa::ui::oa_layer::GameScreen main_menu
);

/// The game an update flow stands in: where the player is, the preferences,
/// the layer the update windows show on, and what only the game can do.
class UpdateGame {
  public:

    virtual ~UpdateGame() = default;

    /// Returns the run's options.
    ///
    /// @return the options
    [[nodiscard]] virtual const StartOptions& options() const = 0;

    /// Returns the preference values as the run last read or changed them.
    ///
    /// @return the values
    [[nodiscard]] virtual oa::platform::preferences::Values& values() = 0;

    /// Changes the preference values and stores them. A file that cannot be
    /// written is logged: an update never ends a game.
    ///
    /// @param change makes the change
    virtual void keep(const std::function<void(oa::platform::preferences::Values&)>& change) = 0;

    /// Puts other values in the place of all the preferences, and stores them.
    ///
    /// @param values the values
    /// @throws std::exception when they cannot be stored; the old ones then stay
    virtual void replace(oa::platform::preferences::Values values) = 0;

    /// Returns the preferences file the run reads and writes.
    ///
    /// @return the file; empty when the run keeps none
    [[nodiscard]] virtual std::filesystem::path preferences_file() const = 0;

    /// Returns the language the interface shows.
    ///
    /// @return its tag, such as `en`
    [[nodiscard]] virtual std::string_view language() const = 0;

    /// Returns the game's name in the report of a check, which is for
    /// reference only: a release is the same for both games.
    ///
    /// @return `ta` or `tak`
    [[nodiscard]] virtual std::string_view reported_name() const = 0;

    /// Returns the layer the update windows show on.
    ///
    /// @return the layer
    [[nodiscard]] virtual oa::ui::oa_layer::OaLayer& layer() = 0;

    /// Returns the game's own name of its main menu.
    ///
    /// @return the screen
    [[nodiscard]] virtual oa::ui::oa_layer::GameScreen main_menu() const = 0;

    /// Tells whether a battle is played or its screen is up.
    ///
    /// @return true in a battle
    [[nodiscard]] virtual bool in_match() const = 0;

    /// Tells whether the main menu is up, whatever is open over it.
    ///
    /// @return true at the main menu
    [[nodiscard]] virtual bool menu_reached() const = 0;

    /// Tells whether the main menu is up and the player is not on the way to
    /// another screen, so that a window may be queued for it.
    ///
    /// @return true when one may
    [[nodiscard]] virtual bool at_menu() const { return menu_reached(); }

    /// Tells whether the game is asking the player about the release itself,
    /// so that the main menu's question stays away.
    ///
    /// @return true while it is
    [[nodiscard]] virtual bool asks_itself() const { return false; }

    /// Tells whether the main menu shows on its own, with no window over it.
    ///
    /// @return true when a prompt may be shown there
    [[nodiscard]] virtual bool menu_settled() = 0;

    /// Looks for a new release because the player asked.
    virtual void check() = 0;

    /// Ends the run.
    ///
    /// @param status the program's exit status
    /// @param roll_back the player asked for the kept version
    virtual void quit(int status, bool roll_back) = 0;

    /// Tells whether this run can show a page in a browser.
    ///
    /// @return false where the page's address is told instead
    [[nodiscard]] virtual bool opens_pages() const = 0;

    /// Shows a page in the browser.
    ///
    /// @param address the page
    virtual void open_page(const std::string& address) = 0;

    /// Shows a folder in the system's file manager.
    ///
    /// @param folder the folder
    virtual void open_folder(const std::filesystem::path& folder) = 0;
};

/// What a run keeps of a new release beside its check: the questions asked,
/// the download and the install.
struct UpdateRecord : UpdateSchedule {
    /// The worker that reports a check to the address its feed names. Empty
    /// until a check is first reported.
    std::unique_ptr<update::Pinger> pinger;
    /// The report's generation already logged.
    uint64_t seen_ping_generation = 0;
    /// The release the question was queued for this run. Empty when it has
    /// not been asked, or a match closed it before an answer, so the next
    /// settled menu asks again. Later, Skip and Update leave it set. A
    /// higher release still asks.
    std::optional<int64_t> offered_release;
    /// The page that question opens. Empty when the feed named none. Set
    /// with `offered_release`, so a later check cannot change the page.
    std::optional<std::string> offered_page;
    /// The Updated notice has been queued this run.
    bool updated_notice_shown = false;
    /// --rolled-back-from has been applied to the preferences and the state.
    bool roll_back_bookkept = false;
    /// A settled menu has confirmed this build, or there was nothing to confirm.
    bool version_confirmed = false;
    /// The "Back on {version}" question has been queued this run.
    bool roll_back_prompted = false;
    /// `kept_version` has been read from state.json this run.
    bool kept_loaded = false;
    /// The version state.json keeps. Empty when none is kept.
    std::string kept_version;
    /// state.json, read with `kept_version`, names this build installed and
    /// not yet confirmed. A settled menu confirms it (`version_confirmed`).
    bool installed_unconfirmed = false;
    /// This build's version, as the update centre names it. Empty until read.
    std::string running_version;
    /// The helper's last receipt, read once for the update centre. A receipt
    /// shown at the menu replaces it.
    std::optional<update::Receipt> receipt;
    /// `receipt` has been read this run.
    bool receipt_loaded = false;
    /// The helper's receipt as this run last read it: at its first tick, and
    /// again where the settled menu shows a receipt. A different receipt at
    /// the quit means a helper ran since, started by another copy of the
    /// game, and the quit does not hand a release over (update::hand_off_stop).
    std::optional<update::Receipt> receipt_seen;
    /// `receipt_seen` has been read this run.
    bool receipt_seen_read = false;
    /// The way this copy installs, as the update centre names its install
    /// action, for the offer `centre_way_page_only` describes. Meaningful
    /// when `centre_way_known`.
    update::InstallWay centre_way{update::InstallWay::restart};
    /// The route behind `centre_way` installs from the feed's installer.
    bool centre_installer = false;
    /// `centre_way` was found for an offer on its page.
    bool centre_way_page_only = false;
    /// `centre_way` has been found this run.
    bool centre_way_known = false;
    /// What the update centre reads in place of what the runtime knows, so
    /// that each update screen can be drawn in each state. Only the pictures
    /// case of --check-update-download sets it.
    std::optional<update::CentreInputs> pictured;
    /// The ready prompt was queued for this release. A match clears it.
    std::optional<int64_t> ready_prompt_release;
    /// Roll back… was answered with yes: the quit puts the kept version back.
    bool roll_back_asked = false;
    /// The flow has ended the run.
    bool quitting = false;
#if defined(OA_SELF_UPDATE) && OA_SELF_UPDATE
    /// The package download. Empty until one is started.
    std::unique_ptr<update::PackageDownload> download;
    /// The release a download was started for. 0 until then.
    int64_t download_release = 0;
    /// That release's version, as the feed shows it.
    std::string download_version;
    /// The package id the download is fetching.
    std::string download_package;
    /// True when the file is the package's installer.
    bool download_installer = false;
    /// A download of `download_release` has been started, including one that failed.
    bool download_attempted = false;
    /// The route the download is using. Meaningful when `route_known`.
    update::Where route{};
    /// `route` has been filled for the offer now held.
    bool route_known = false;
    /// A missing route has already been logged.
    bool logged_route = false;
    /// The version that is running, for the plan's kept-version line.
    std::string from_version;
    /// Starts the helper. Null records the start instead of making it.
    bool (*start_helper)(
        void* context,
        const std::filesystem::path& helper,
        const std::vector<std::string>& arguments,
        std::string& why
    ){};
    /// What `start_helper` is called with. The state itself, for a recorded start.
    void* helper_context{};
    /// The helper start has been chosen for this run.
    bool helper_chosen = false;
    /// The helper a hand-off asked to start, and the arguments it was given.
    std::string helper;
    std::vector<std::string> helper_arguments;
    /// A hand-off asked the hooks to start the helper.
    bool handed = false;
    /// macOS has been asked where this copy is running from.
    bool mac_facts_known = false;
    /// This copy is running from a protected place.
    bool mac_translocated = false;
    /// The bundle to show in Finder. Empty when this copy is not a bundle.
    std::string mac_bundle;
    /// The move prompt has been queued this run.
    bool mac_move_offered = false;
#endif
};

/// The way itself, over a run's record and the game it stands in.
class UpdateFlow {
  public:

    /// Makes the flow of a record, which outlives it. It stands in no game yet.
    ///
    /// @param record what the run keeps
    explicit UpdateFlow(UpdateRecord& record) : update_(&record) {}

    /// Gives it the game it stands in, before anything else is asked of it.
    ///
    /// @param game the game, which outlives the flow
    void stand_in(UpdateGame& game) noexcept { game_ = &game; }

    /// Tells whether it stands in a game.
    ///
    /// @return true after stand_in
    [[nodiscard]] bool stands() const noexcept { return game_ != nullptr; }

    /// Each frame, before tick: takes the worker's answer. A check that is
    /// finished is remembered in the preferences and reported to the address
    /// its feed names, and a finished report is logged.
    void follow_check();

    /// Each frame: asks about an offered release, moves a download, shows the
    /// pill, the ready prompt and the notices, counts the settled main menu's
    /// frames, and quits a --update-and-quit run when the file is ready.
    void tick();

    /// Starts an entry's wait on first use and checks its half-minute limit.
    ///
    /// @param[in,out] began start in milliseconds, zero for a fresh wait
    /// @return true once the wait has expired
    [[nodiscard]] static bool entry_timed_out(int64_t& began);

    /// Takes a fresh feed answer for an expansion.
    ///
    /// @param answered the worker's snapshot
    /// @param quiet a run with nobody to answer, which logs an offer and goes on
    /// @return the offer, a failed check, or leave to go on
    [[nodiscard]] oa::ui::game_switch::EntryUpdate
    entry_answer(const update::CheckSnapshot& answered, bool quiet);

    /// Follows an expansion's accepted update through to the restart.
    ///
    /// @param action start, poll or cancel the download
    /// @return the next step and what to tell the player
    [[nodiscard]] oa::ui::game_switch::EntryUpdate
    entry_download(oa::ui::game_switch::EntryAction action);

    /// Applies --rolled-back-from to the preferences and the state, once.
    ///
    /// The Linux launcher leaves the unconfirmed bad version in the state.
    /// A helper that already restored only leaves the prompt to show.
    void settle_roll_back();

    /// Downloads the offered package where this install has a route.
    ///
    /// A match, a page-only offer and an install with no route do not start
    /// one. One already fetching or ready for this release is left as it is.
    ///
    /// @return true when a download is running or the package is ready
    bool start_download();

    /// Starts the offered download again after it stopped.
    void retry_download();

    /// Queues "Updated to {version}" once, when this start was newer than
    /// --updated-from and the main menu has settled.
    void offer_updated_notice();

    /// Queues "Back on {version}" once the main menu has settled.
    void offer_roll_back_prompt();

    /// Queues the ready prompt when a verified package is waiting.
    void offer_ready();

    /// Returns the update centre's state: where the check, the download and
    /// an install stand, the versions, the bytes and the actions it allows
    /// (oa::app::update::centre_state).
    ///
    /// @return the state
    [[nodiscard]] update::Centre centre_now();

    /// Returns the header note beside the version.
    ///
    /// @return the centre's short words; empty when nothing is fetching or ready
    [[nodiscard]] std::string header_note();

    /// Carries out one of the update centre's actions.
    ///
    /// @param action the action, one of the state's
    void take_action(update::Act action);

    /// Does what a button of Settings' Updates asks.
    ///
    /// @param[in,out] dialog the open dialog
    /// @param action the button's action
    /// @return false when the button is not one of Updates'
    bool take_button(
        oa::ui::engine_settings::Dialog& dialog, oa::ui::engine_settings::DialogAction action
    );

    /// Paints the state onto Settings' Updates: the card, the rows and the
    /// header note.
    ///
    /// @param[in,out] dialog the open dialog
    /// @return true when a shown field changed
    bool paint(oa::ui::engine_settings::Dialog& dialog);

    /// Opens the page of the release the question offered: its install page
    /// where it is installed by hand, its own page otherwise. A machine with
    /// no browser names the page instead of opening it.
    ///
    /// @param release_notes open the release's own page, where its notes are,
    ///        even where it is installed by hand
    void open_release_page(bool release_notes = false);

    /// Puts the keys' focus on the pill, or takes it off.
    ///
    /// @param on true to put it there
    /// @return false when no pill shows
    bool focus_pill(bool on);

    /// Opens the update centre, as a press on the pill does. Does nothing
    /// without a pill.
    void press_pill();

    /// Tells whether a verified package is waiting to be installed at a
    /// normal exit.
    ///
    /// @return true when that exit should start the helper
    [[nodiscard]] bool hand_off_requested() const;

    /// Writes the install plan and starts oa-update, or records that start.
    ///
    /// A helper that cannot start leaves the package ready and says why.
    /// Nothing is handed over while the release is held, while a helper is at
    /// work, or after a helper another copy of the game started has run since
    /// this run read the receipt (hand_off_stopped).
    void hand_off();

    /// Writes a roll-back plan and starts oa-update, or records that start.
    void hand_off_roll_back();

    /// Tells whether this run started the helper, or recorded that start.
    ///
    /// @return true after a hand-off
    [[nodiscard]] bool handed_over() const noexcept;

    /// Reads the plan a download check's hand-off wrote, and says whether it
    /// holds. A run that is not that check, and a hand-off that wrote nothing,
    /// have nothing to say.
    ///
    /// @return false when the plan was written and does not read back
    [[nodiscard]] bool report_hand_off() const;

    /// Reads the plan a roll-back check's hand-off wrote. Any other run has
    /// nothing to say.
    ///
    /// @return false when the plan was not written or does not say roll-back
    [[nodiscard]] bool report_roll_back() const;

  private:

    /// Reads the receipt as the run starts, once, so that a quit can tell a
    /// helper another copy of the game started since.
    void read_receipt_seen();

    /// How a question comes up, and which questions return after a battle.
    enum class Prompt {
        notice, ///< wait for the menu, once
        offer,  ///< ask about the release again if a battle interrupted it
        ready,  ///< ask when to install again if a battle interrupted it
        action, ///< show over the window the player acted on
    };

    /// Shows a question at this game's menu scale. A battle closes it.
    ///
    /// @param asked the question
    /// @param host how the game takes an answer
    /// @param prompt when to show it
    void show_question(
        oa::ui::kit::Question asked, oa::ui::oa_layer::QuestionScreen::Host host, Prompt prompt
    );

    /// Queues the update question when a verified check offers a release the
    /// player has not skipped and the main menu is up. A match, Settings or
    /// a message box keeps it waiting. A match that starts while it is open
    /// closes it, and the next settled menu of this run asks again. A copy
    /// macOS is running from a protected place is not offered an update.
    void offer_update();

    /// Queues "Move OA to Applications" once, when macOS is running this
    /// copy from a protected place and the main menu has settled. LATER
    /// dismisses it. SHOW IN FINDER reveals the app. A match closes it and
    /// this run does not ask again.
    void offer_move_to_applications();

    /// Tells whether a run nobody watches must show no update window: it
    /// named no feed of its own.
    [[nodiscard]] bool quiet() const;

    /// Tells whether Download in the background covers the offer now held.
    ///
    /// @return true when the question should stay closed
    [[nodiscard]] bool background_download_covers_offer() const;

    /// Tells whether this quit must not hand the ready release to the helper
    /// (update::hand_off_stop), and says why on the error stream.
    ///
    /// Stopped, the schedule is taken back as the receipt screen takes it
    /// back: a held release keeps waiting for Try again, a release another
    /// copy's helper could not install is held from now on, and one it
    /// installed is spent. A helper still at work keeps the schedule.
    ///
    /// @param updates the data folder's updates directory
    /// @return true when nothing is handed over
    [[nodiscard]] bool hand_off_stopped(const std::filesystem::path& updates);

    /// Marks this build good once the main menu is reached.
    void confirm_installed_version();

    /// Starts the download on its own when Download in the background is on.
    void consider_background_download();

    /// Downloads without a prompt and quits, for --update-and-quit.
    void consider_update_and_quit();

    /// Shows the pill while the centre's state has one.
    void show_pill();

    /// Opens the update centre as a question that follows the state.
    void open_centre();

    /// Ends the run for --update-and-quit, or to install now.
    ///
    /// @param status the program's exit status
    void quit(int status);

    /// Ends the run to put the kept version back.
    void leave_to_roll_back();

    /// Starts the helper, or records the start in a run nobody watches.
    ///
    /// @param helper the helper program
    /// @param arguments its arguments
    /// @return false when it was not started, which is logged
    bool
    start_helper(const std::filesystem::path& helper, const std::vector<std::string>& arguments);

    UpdateGame* game_{};
    UpdateRecord* update_;
};

} // namespace oa::app
