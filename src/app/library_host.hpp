// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's host (Runtime::LibraryHost), which runtime_library.cpp
// drives: the Library's model and its screen's state, the feed its inputs
// come from (LibraryFeed), the pictures it has taken, the updates it keeps
// for the queue, and its worker (LibraryWork), which finds the installed
// packages and their updates and reads and fetches the badge pictures off
// the main thread. The Library itself is a screen of the OA layer
// (Runtime::LibraryScreen, named library).
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/pictures.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/app/mod_summary.hpp"
#include "oa/app/runtime.hpp"
#include "oa/base/threads.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/data/replays/content.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/dry_run.hpp"
#include "oa/data/mutators/verdicts.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/screen.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

/// The name the Library has on the OA layer.
inline constexpr std::string_view library_screen_name = "library";

/// The expansions that were on before a replay turned others on.
inline constexpr std::string_view replay_expansion_preference =
    "open-annihilation.replay-expansions";

/// `wait` until that replay starts, then `play` until the player leaves its
/// end screen. A mod switched for the same replay uses this state too.
inline constexpr std::string_view replay_expansion_state_preference =
    "open-annihilation.replay-expansions-state";

/// Set while a replay is using another mod. The key's presence, not its
/// value, says `replay_mod_preference` holds the player's own folder.
inline constexpr std::string_view replay_mod_marker_preference = "open-annihilation.replay-mod-set";

/// The mod folder that was chosen before that replay. Empty means no mod.
inline constexpr std::string_view replay_mod_preference = "open-annihilation.replay-mod";

/// The tick Watch from jumps to after a restart that switched the mod or the
/// expansions. The next start seeks there once the replay can say where it
/// is, then erases it. Absent means that replay starts at the beginning.
inline constexpr std::string_view replay_watch_from_preference =
    "open-annihilation.replay-watch-from";

/// Minimaps the Library has decoded. Defined in runtime_library.cpp: this
/// header stays free of the preview cache, which the rest of the app does
/// not include. The host holds them because the Library's inputs are built
/// here and the screen asks for the rows it shows.
struct MapPreviewState;

/// The Replays section's own state: the index of the Recordings folder, the
/// worker that reads the folder, the pictures of the rows' maps and the
/// replay being watched. Defined in runtime_library_replays.cpp.
struct ReplayShelf;

/// Core Prime's replay list: the pages kept for a minute, and the worker
/// that reads the feed and downloads one `.oademo`. Defined in
/// runtime_library_core_prime.cpp.
struct CorePrimeShelf;

/// A Core Prime sign-in and the shares it sends. Defined in
/// runtime_library_share.cpp. The session token stays here for this run.
struct CoreShareShelf;

/// Finds what the Replays section draws cut short, for the checks that read
/// text a layout shortens before the kit can see it: a filter, a menu item or
/// field, a button or a fact's label that is not drawn whole, and any text of
/// the replay's card that ends in an ellipsis.
///
/// @param list what the Library draws
/// @param model the Library's model, which says what each word should be
/// @param card the selected replay's card, or Compact's page, is on screen
/// @param menu the drop-down that is open
/// @param window_width the window's width; 960 is Regular, where a row keeps a readable map name
/// @param lone_warning_cut the Export dialog's warning, when it is alone on
///     its page, may end its last line with the kit's ellipsis: the dialog
///     cuts a warning taller than the page that way
/// @return a line for each word that is cut or missing; none when every word is whole
std::vector<std::string> replay_texts_cut(
    const oa::ui::kit::DisplayList& list,
    const oa::ui::library::Library& model,
    bool card,
    oa::ui::library::MenuKind menu,
    int32_t window_width,
    bool lone_warning_cut = false
);

/// Stops a replay shelf's worker, joining it, and frees the shelf.
///
/// @param shelf the shelf; null frees nothing
void destroy_replay_shelf(ReplayShelf* shelf) noexcept;

/// Stops Core Prime's worker, joining it, and frees the shelf.
///
/// @param shelf the shelf; null frees nothing
void destroy_core_prime_shelf(CorePrimeShelf* shelf) noexcept;

/// Stops the sign-in and share worker, joining it, wipes any password or
/// token still queued, and frees the shelf.
///
/// @param shelf the shelf; null frees nothing
void destroy_core_share_shelf(CoreShareShelf* shelf) noexcept;

/// Where the Library's inputs come from, and where its downloads go. The
/// runtime fills it from the content service, the Library's worker and the
/// download queue (queue_download); --check-library fills it with fixtures
/// and starts no download.
struct LibraryFeed {
    void* context{}; ///< passed back to each function
    /// Returns everything the Library is built from now. Null shows an empty
    /// Library.
    oa::ui::library::Inputs (*inputs)(void* context){};
    /// Returns a count that moves on whenever inputs would give something
    /// else. Null never moves: the Library is built once.
    uint64_t (*generation)(void* context){};
    /// Queues one package of a registry for download, GET's or UPDATE's.
    /// Null queues nothing.
    ///
    /// Returns the queue item, or nothing when it was refused, why saying
    /// why when it is not null.
    std::optional<uint64_t> (*enqueue)(
        void* context,
        std::string_view registry,
        std::string_view key,
        content::DownloadReason reason,
        std::string* why
    ){};
    /// Cancels the download of one package of a registry that has not ended.
    /// Null cancels nothing.
    void (*cancel)(void* context, std::string_view registry, std::string_view key){};
    /// Queues one package's failed download of a registry again. Null queues
    /// nothing.
    void (*retry)(void* context, std::string_view registry, std::string_view key){};
    /// Tells whether a registry is built in: the Registry::built_in inputs
    /// gives it. Null tells that none is.
    bool (*built_in)(void* context, std::string_view registry){};
    /// The verdict remembered for an installed mutator with its default
    /// options against the mod being played. Called on the main thread.
    /// Null remembers none.
    std::optional<oa::data::mutators::VerdictRecord> (*remembered_verdict)(
        void* context, std::string_view id
    ){};
    /// Starts a check of an installed mutator with its default options
    /// against the mod being played, and returns the work the Library's
    /// worker runs. Called on the main thread. The work gives the verdict,
    /// or nothing when it is cancelled. An empty function means the check
    /// could not start. Null: the host checks nothing, and the Library
    /// leaves every verdict unset.
    std::function<std::optional<oa::data::mutators::VerdictRecord>(
        const std::atomic<bool>& cancel
    )> (*start_check)(void* context, std::string_view id){};
    /// Keeps a verdict the worker found, for the installed mutator with its
    /// default options against the mod being played. Called on the main
    /// thread. Null keeps nothing.
    void (*keep_verdict)(
        void* context, std::string_view id, const oa::data::mutators::VerdictRecord& record
    ){};
    /// The verdict remembered for an installed brain against the game being
    /// played. Called on the main thread. Null remembers none.
    std::optional<oa::ui::library::Verdict> (*remembered_brain_verdict)(
        void* context, std::string_view id
    ){};
    /// Starts a check of an installed brain against the game being played,
    /// and returns the work the Library's worker runs. Called on the main
    /// thread: it gathers the game's facts and does not load the brain.
    /// The work gives the verdict, or nothing when it is cancelled. An empty
    /// function means the check could not start. Null: the host checks no
    /// brain, and every brain's verdict stays unset.
    std::function<std::optional<oa::ui::library::Verdict>(
        const std::atomic<bool>& cancel
    )> (*start_brain_check)(void* context, std::string_view id){};
    /// Keeps a verdict the worker found, for the installed brain against the
    /// game being played. Called on the main thread. Null keeps nothing.
    void (*keep_brain_verdict)(
        void* context, std::string_view id, const oa::ui::library::Verdict& verdict
    ){};
    /// Tells whether inputs lists the installed packages yet: a Library
    /// opened again after a soft restart waits for them
    /// (Runtime::reopen_kept_library), so that no entry moves as they
    /// arrive. Null: inputs lists them from its first call.
    bool (*installed_listed)(void* context){};
};

/// Which kind of check a job on the Library's one queue is.
enum class CheckKind : uint8_t {
    mutator, ///< a mutator's dry run
    brain,   ///< a brain's load and fits
};

/// What a remembered brain verdict is for: the brain and the game it was
/// checked against. Another version, package or mod does not show this one.
struct BrainVerdictKey {
    /// The brain's id.
    std::string id{};
    /// The manifest's version, as text.
    std::string version{};
    /// The package file's SHA-256, hex, or empty when the folder has none.
    std::string package_sha256{};
    /// The played mod's id. The base game is `ta-3.1c`.
    std::string mod_id{};
    /// The played mod's version. The base game is `3.1c`.
    std::string mod_version{};

    /// @return true when every field is the same
    bool operator==(const BrainVerdictKey&) const = default;
};

/// One mutator that is On, for the list a check is about.
///
/// A member of that list whose id is here takes these options and this clash
/// mode. Every other member takes its defaults.
struct MutatorCheckChoice {
    /// The mutator's id.
    std::string id{};
    /// Each option's id and the text of its value, in the order shown.
    std::vector<std::pair<std::string, std::string>> options{};
    /// The clash mode in force. Empty when the player did not choose one.
    std::optional<oa::formats::oamut::ClashMode> clashes{};
};

/// One check handed to the Library's worker.
struct MutatorCheck {
    /// The mutator's id.
    std::string id{};
    /// The work the worker runs, not the main thread. Empty when the main
    /// thread still has to call `start_check` for a check that is waiting.
    std::function<std::optional<oa::data::mutators::VerdictRecord>(const std::atomic<bool>&)>
        work{};
    /// The key the job carries, kept with it until the verdict is kept or the
    /// check is dropped. Empty for a fixture's check, which keeps nothing of
    /// its own.
    std::optional<oa::data::mutators::VerdictKey> key{};
    /// Which check this is. A waiting brain does not replace a waiting mutator
    /// of the same id, and the other way round.
    CheckKind kind{CheckKind::mutator};
    /// The work a brain check runs. Empty when `kind` is a mutator, or when
    /// the main thread still has to call `start_brain_check`.
    std::function<std::optional<oa::ui::library::Verdict>(const std::atomic<bool>&)> brain_work{};
    /// The key a brain job carries. Empty for a mutator, and for a fixture.
    std::optional<BrainVerdictKey> brain_key{};
};

/// What a check left for the main thread.
struct MutatorCheckOutcome {
    /// The mutator's id.
    std::string id{};
    /// The check was cancelled, or gave no verdict. Nothing is kept.
    bool cancelled{};
    /// The verdict, when the check finished and was not cancelled.
    std::optional<oa::data::mutators::VerdictRecord> record{};
    /// The key the job carried. Empty when the check had none.
    std::optional<oa::data::mutators::VerdictKey> key{};
    /// Which check this was.
    CheckKind kind{CheckKind::mutator};
    /// The brain's verdict, when a brain check finished and was not cancelled.
    std::optional<oa::ui::library::Verdict> brain{};
    /// The key a brain job carried. Empty when the check had none.
    std::optional<BrainVerdictKey> brain_key{};
};

/// The Library's worker: one thread of its own, started at its first job and
/// joined as the host goes, which finds the installed packages and the
/// updates the catalogues offer for them after a catalogue refresh or an
/// install, and reads and fetches the badge pictures asked for. What it
/// found is kept under its lock for the main thread to read.
struct LibraryWork {
    base::threads::Mutex
        mutex{}; ///< guards every member below but cancel, check_cancel and pictures
    base::threads::ConditionVariable wake{}; ///< signalled when a job is due or the worker stops
    base::threads::Thread thread{};          ///< the worker, once started
    bool started{};                          ///< the worker was started
    bool stop{};                             ///< the worker stops at its next wait
    /// Set as the worker stops: a picture's fetch ends within 50 milliseconds.
    std::atomic<bool> cancel{false};
    /// Set when a match starts, so a running check stops. Distinct from
    /// `cancel`, which also stops the worker and picture fetches.
    std::atomic<bool> check_cancel{false};
    /// The next search for updates is due: list the installed packages
    /// again, match them to the catalogues and find their updates.
    bool updates_due{};
    std::shared_ptr<const content::Snapshot> snapshot{}; ///< the catalogues the next search reads
    std::filesystem::path user_folder{};                 ///< the player's folder it lists
    /// The packages the last search found installed, in list_installed's order.
    std::vector<content::InstalledPackage> installed{};
    std::vector<content::Match> matches{};  ///< the catalogue release each is matched to
    std::vector<content::Update> updates{}; ///< the updates the catalogues offer for them
    std::vector<ModBadge>
        installed_badges{}; ///< each installed package's own picture; empty for none
    /// Each installed package's mutator facts, in `installed`'s order. Unset
    /// for every other kind. The names are empty until the main thread
    /// resolves them from the other inputs.
    std::vector<std::optional<oa::ui::library::MutatorFacts>> installed_mutators{};
    /// The Mutators folder as the last search listed it.
    oa::data::mutator_library::Listing mutator_listing{};
    /// Each installed package's brain facts, in `installed`'s order. Unset
    /// for every other kind. The names are empty until the main thread
    /// resolves them from the other inputs.
    std::vector<std::optional<oa::ui::library::BrainFacts>> installed_brains{};
    /// The Brains folder as the last search listed it. Read on the worker.
    oa::data::brain_library::Listing brain_listing{};
    /// Each installed package's key-layout facts, in `installed`'s order.
    /// Unset for every other kind. Own-change folders are not packages.
    std::vector<std::optional<oa::ui::library::KeyLayoutFacts>> installed_keys{};
    /// How many actions `own-oa-default` names. The built-in layout has no package.
    uint32_t default_layout_own_changes{};
    uint64_t searches{};  ///< counts the searches done
    bool pictures_due{};  ///< pictures wait to be read or fetched
    bool match_running{}; ///< a match runs: nothing is fetched
    /// A check is due. The worker runs `check_job`, or records a cancelled
    /// outcome when a match has started.
    bool check_due{};
    /// The check the worker runs. Set on the main thread and taken by the worker.
    std::optional<MutatorCheck> check_job{};
    /// The checks that wait until the running one ends, oldest first. One
    /// check runs at a time. A newer check of the same mutator replaces its
    /// waiting one; a check of another mutator waits behind it, so the
    /// picker's checks of several On mutators each run. Empty work means
    /// the main thread calls `start_check` when its turn comes. Work already
    /// set is run as it is.
    std::vector<MutatorCheck> checks_waiting{};
    /// The result the worker left for the main thread.
    std::optional<MutatorCheckOutcome> check_outcome{};
    /// The pictures asked for, read and fetched; its own lock guards it.
    std::unique_ptr<content::PictureCache> pictures{};
    /// The digests of the mutator folders that carry no package SHA-256.
    /// Each search makes them, so the main thread's Library and picker read
    /// no such folder again until it changes. Its own lock guards it.
    oa::data::mutators::FolderDigests mutator_digests{};
};

/// An update queued from the Library, kept so that the queue line still says
/// what it changes once its update note is gone.
struct KeptUpdate {
    std::string registry{};       ///< the package's registry
    oa::ui::library::Kind kind{}; ///< its kind
    std::string key{};            ///< its key
    /// Whether the update changes the rules saved games are tied to, as its
    /// update note said when it was queued.
    oa::ui::library::UpdateNote::Rules rules{oa::ui::library::UpdateNote::Rules::same};
    std::string from{}; ///< what ROLL BACK restores, as change_texts gives it
    std::string to{};   ///< what the update installs
};

/// The longest a run a switch of the mod in the Library began waits, from
/// its first frame on the main menu, for the Library's feed to list the
/// installed packages before it opens the Library again anyway, and for the
/// main menu to let it open at all, in milliseconds. A Library that has not
/// opened by then is dropped.
inline constexpr uint32_t kept_library_wait_ms = 5000;

/// What the Library showed when a switch of the mod from it ended a run.
/// The next run opens it again with them.
struct Runtime::LibraryReturn {
    oa::ui::library::Tab tab{oa::ui::library::Tab::active}; ///< the tab shown
    /// Each tab's own filter, by Tab's order.
    std::array<oa::ui::library::Filter, oa::ui::library::tab_total> filters{};
    std::string tag{};                                  ///< the tag shown; empty for every tag
    std::string query{};                                ///< the search
    std::optional<oa::ui::library::EntryId> selected{}; ///< the entry selected; none for none
    int32_t selected_row{-1}; ///< its place among the entries shown, from 0; -1 for none
    int32_t list_scroll{};    ///< how far the list was scrolled, in points
    bool details_open{};      ///< the selected entry's details were open
    bool details_page{};      ///< they showed as their own page
    /// The Replays section's filter, kind and sort.
    oa::ui::library::ReplayFilter replay_filter{oa::ui::library::ReplayFilter::this_month};
    std::string replay_kind{}; ///< the kind shown; empty for every kind
    oa::ui::library::ReplaySort replay_sort{oa::ui::library::ReplaySort::newest}; ///< the order
    /// The replay selected, by its path below Recordings, or a Core Prime
    /// replay's id; none for none.
    std::optional<std::string> replay{};
    bool replay_page{}; ///< Compact showed the replay's own page
    /// Which list the Replays section showed.
    oa::ui::library::ReplaySource replay_source{oa::ui::library::ReplaySource::computer};
    /// Core Prime's filter, when that list was showing.
    oa::ui::library::CorePrimeFilter core_filter{oa::ui::library::CorePrimeFilter::latest};
    std::string core_planet{}; ///< the planet that list showed; empty for none
    /// Why the replay a switch restarted for could not be played, which its
    /// card says, empty when nothing says why; none when it was not refused.
    std::optional<std::string> refusal{};
};

/// The Library's host: its model and screen state, its feed, the pictures
/// it holds, the updates it keeps for the queue and its worker.
struct Runtime::LibraryHost {
    /// Makes the host, its worker not started.
    LibraryHost() = default;

    /// Stops the worker and joins it, within a second even while it fetches.
    ~LibraryHost();

    LibraryHost(const LibraryHost&) = delete;
    LibraryHost& operator=(const LibraryHost&) = delete;

    oa::ui::library::Library model{};     ///< the Library's model
    oa::ui::library::ScreenState state{}; ///< its screen's hover, focus, scroll and search
    LibraryFeed feed{};                   ///< where its inputs come from
    bool own_feed{true};                  ///< the feed is the runtime's own
    bool refreshed{};                     ///< the model was built from the feed once
    /// The Replays rows were put in by a check. Every path that fills the
    /// Replays inputs keeps them, including a rebuild of the Library.
    bool replays_held{};
    uint64_t feed_generation{};    ///< the feed's generation the model was built at
    uint64_t service_generation{}; ///< the content service's generation last searched at
    uint64_t queue_generation{};   ///< the download queue's generation last read
    uint64_t model_revision{};     ///< counts the model's rebuilds
    std::size_t update_count{};    ///< the updates that can be installed (update_count)
    /// The pictures taken from the worker, by address: badges and registry
    /// icons. They stay while the host lives.
    std::map<std::string, oa::ui::library::Badge> badges{};
    /// The logo the game ships, decoded once for a built-in registry that
    /// names it. Never fetched.
    std::optional<oa::ui::library::Badge> shipped_logo{};
    bool shipped_logo_tried{}; ///< true once the logo was decoded, or the decode failed
    /// Minimaps decoded for the rows on screen. Null until the host is made.
    /// The type lives in runtime_library.cpp.
    std::unique_ptr<MapPreviewState> previews{};
    /// The Replays section's own state; made at its first use
    /// (replay_shelf). The type lives in runtime_library_replays.cpp.
    std::unique_ptr<ReplayShelf, void (*)(ReplayShelf*) noexcept> replays{
        nullptr, destroy_replay_shelf
    };
    /// Core Prime's list and its download. Made at its first use
    /// (core_prime_shelf). The type lives in runtime_library_core_prime.cpp.
    std::unique_ptr<CorePrimeShelf, void (*)(CorePrimeShelf*) noexcept> core_prime{
        nullptr, destroy_core_prime_shelf
    };
    /// Sign-in and share. Made at the first sign-in or share. The type lives
    /// in runtime_library_share.cpp.
    std::unique_ptr<CoreShareShelf, void (*)(CoreShareShelf*) noexcept> core_share{
        nullptr, destroy_core_share_shelf
    };
    /// Each listing's picture's address, by registry and key, as the last
    /// inputs resolved it.
    std::map<std::pair<std::string, std::string>, std::string> picture_urls{};
    std::vector<KeptUpdate> kept_updates{};  ///< the updates queued from the Library
    std::vector<uint64_t> installed_items{}; ///< the queue's items seen installed
    /// The installed-data reading a finished queue item was first listed
    /// against, by the queue's item id. A later reading of the installed
    /// packages no longer lets that item hide its update.
    std::map<uint64_t, uint64_t> finished_scans{};
    LibraryWork work{}; ///< the worker and what it found
    /// The package whose check is running. Empty when none is.
    std::string checking_id{};
    /// Which kind `checking_id` names. A mutator and a brain may share an id.
    CheckKind checking_kind{CheckKind::mutator};
    /// A check was handed to the worker and has not come back.
    bool check_open{};

    /// A verdict read from the file, or found missing, by the key of its list.
    /// A dry run that is kept replaces that key's entry. The main thread only.
    struct CachedVerdict {
        oa::data::mutators::VerdictKey key{}; ///< the list, the mod and the engine version
        /// The stored record. Nothing means the file held none for this key.
        std::optional<oa::data::mutators::VerdictRecord> record{};
    };

    std::vector<CachedVerdict> verdict_cache{};
    /// Moves when a verdict is kept, so the picker rebuilds its list.
    uint64_t verdict_generation{};
    /// The key `start_check` just prepared, taken by the host onto the job.
    /// The main thread only.
    std::optional<oa::data::mutators::VerdictKey> prepared_key{};
    /// The key of the verdict `keep_verdict` is about to keep. The main thread only.
    std::optional<oa::data::mutators::VerdictKey> delivered_key{};

    /// A brain verdict kept for this run, by the brain and the game it was
    /// checked against. Nothing is written to disk. The main thread only.
    struct RememberedBrainVerdict {
        BrainVerdictKey key{};              ///< the brain and the game
        oa::ui::library::Verdict verdict{}; ///< what the check found
    };

    std::vector<RememberedBrainVerdict> brain_verdicts{};
    /// The key `start_brain_check` just prepared, taken onto the job.
    /// The main thread only.
    std::optional<BrainVerdictKey> prepared_brain_key{};
    /// The key of the brain verdict `keep_brain_verdict` is about to keep.
    /// The main thread only.
    std::optional<BrainVerdictKey> delivered_brain_key{};

    /// How many times a Library rebuild, or the picker's own list, listed the
    /// Mutators folder to resolve the verdicts it shows. The worker's search
    /// for updates is not counted. A check reads this.
    uint64_t shown_listings{0};
    /// True while the pass below holds: the listing, the verdict file and
    /// each row's key were made, and nothing they rest on changed since.
    bool shown_ready{false};
    /// True once this rebuild has asked whether the pass still holds. Each
    /// rebuild clears it.
    bool shown_checked{false};
    /// The worker's search count the pass listed the folder at.
    uint64_t shown_searches{};
    /// The installed mutators the rebuild was given when the pass was made:
    /// each one's key, folder, version and release.
    std::string shown_installed{};
    /// The listing every shown list resolves from.
    oa::data::mutator_library::Listing shown_listing{};
    /// The mod digest shared by every verdict key of the pass.
    oa::base::sha256::Digest shown_mod{};
    /// The clash mode the pass's keys were made with.
    oa::formats::oamut::ClashMode shown_clash{};
    /// The verdict file, read once for the pass. A verdict kept later is in
    /// `verdict_cache`.
    std::vector<oa::data::mutators::RememberedVerdict> shown_stored{};

    /// One row's verdict key and whether its list declares the maps layer.
    struct ShownRow {
        /// The key of the row's list; nothing when the list cannot be resolved.
        std::optional<oa::data::mutators::VerdictKey> key{};
        bool maps{}; ///< the last mutator of the list declares the maps layer
    };

    /// Each row's key, by mutator id, made once for the pass.
    std::map<std::string, ShownRow, std::less<>> shown_rows{};
    /// Whether the last mutator of the list resolved for an id declares the
    /// maps layer.
    std::map<std::string, bool, std::less<>> shown_maps{};
    /// The entry a Library opened again after a soft restart selects once
    /// its feed lists it, while the player has not selected another; none
    /// for none (select_kept).
    std::optional<oa::ui::library::EntryId> kept_selection{};
    /// The selection the Library showed as kept_selection was last applied.
    std::optional<oa::ui::library::EntryId> kept_selection_shown{};
    /// The replay a restarted run still has to select, once Recordings has
    /// been read. None once that row is selected, or when the return named none.
    std::optional<std::string> kept_replay{};
    /// How far that replay's list was scrolled, in points.
    int32_t kept_replay_scroll{};
    /// Compact showed that replay's own page.
    bool kept_replay_page{};
    /// The share question opens once kept_replay is selected.
    bool share_kept_replay{};
    /// A share chosen while signed out. Sign-in success opens that recording's
    /// share question. Closing the sign-in, signing out, or a plain Sign in
    /// forgets it. close_sign_in itself does not: success closes the question
    /// and then opens the share.
    std::optional<std::string> share_after_sign_in{};

    /// Selects kept_selection when it shows, and forgets it then. Until it
    /// shows, the visible mod with the same key is selected, when there is
    /// one: the catalogue that names its registry may not have arrived yet.
    /// A selection it changes is brought into view (ScreenState::reveal_row).
    void select_kept();

    /// Selects kept_replay once Recordings has been read, at the scroll the
    /// return kept, and forgets it then. Until that row is listed, it stays.
    /// Opening the Library again forgets it.
    void select_kept_replay();

    /// Returns the selected entry's place among the visible entries.
    ///
    /// @return its place from 0; -1 while none is selected
    [[nodiscard]] int32_t selected_row() const;

    /// Starts the worker when it has not started.
    ///
    /// @return false when the worker could not start
    bool ensure_worker();

    /// Returns the Replays section's state, made at its first use.
    ///
    /// @return the shelf
    ReplayShelf& replay_shelf();

    /// Tells whether a Watch from is still to jump into the replay on show:
    /// one waiting for the replay to say where it is, or one a restart for
    /// its content carries in the preferences.
    ///
    /// @param runtime the running app
    /// @return true while the jump has not been asked for
    [[nodiscard]] bool replay_jump_waiting(const Runtime& runtime);

    /// Returns Core Prime's list, made at its first use.
    ///
    /// @return the shelf
    CorePrimeShelf& core_prime_shelf();

    /// Takes what Core Prime's worker has read since the last call, asks for
    /// the next page when the list is scrolled to its end, and the selected
    /// replay's details when they have not arrived. Called on the main thread.
    ///
    /// @param runtime the runtime
    void pump_core_prime(Runtime& runtime);

    /// Asks the feed whether Core Prime lists the battle selected on this
    /// computer, and clears that question when the selection is not one.
    ///
    /// @param runtime the runtime
    /// @param shelf Core Prime's list
    /// @param[in,out] changed set when the card's claim changes
    void sync_battle(Runtime& runtime, CorePrimeShelf& shelf, bool& changed);

    /// Returns the sign-in shelf, made at its first use.
    ///
    /// @return the shelf
    CoreShareShelf& core_share_shelf();

    /// Takes a finished sign-in or share and sends the next one. Called on
    /// the main thread, including while the Core Prime list is not showing.
    ///
    /// @param runtime the runtime
    void pump_core_share(Runtime& runtime);

    /// The signed-in handle. Empty when this run is signed out.
    ///
    /// @return the handle
    [[nodiscard]] std::string signed_handle() const;

    /// How many bytes a share will send. A check sets this below the file
    /// so the refusal happens before the request.
    ///
    /// @param bytes the limit
    void set_share_byte_limit(uint64_t bytes);

    /// Copies sign-in and the last share onto the Replays inputs.
    ///
    /// @param[out] inputs the Replays inputs
    void publish_account(oa::ui::library::ReplayInputs& inputs);

    /// Sign in, sign out, share and open a shared replay.
    ///
    /// @param runtime the runtime
    /// @param result what the screen asked for
    /// @return false; these presses leave the Library open
    bool take_share_action(Runtime& runtime, const oa::ui::library::ScreenResult& result);

    /// Fetches one Core Prime replay by id and shows it, even when no loaded
    /// page holds it yet.
    ///
    /// @param runtime the runtime
    /// @param id the replay's id
    void open_core_replay(Runtime& runtime, const std::string& id);

    /// Copies Core Prime's list into the Replays inputs. It leaves the rows
    /// from this computer, and a Get that is in flight, as they are.
    ///
    /// @param[out] inputs the Replays inputs
    void publish_core_prime(oa::ui::library::ReplayInputs& inputs);

    /// What one replay still needs, compared once for the catalogue now held.
    ///
    /// @param runtime the runtime
    /// @param replay the replay, including its needs
    /// @return the gaps
    std::vector<oa::data::replays::ContentGap>
    replay_gaps(Runtime& runtime, const oa::data::replays::Replay& replay);

    /// What a press to watch can do once the replay's file is on disk.
    enum class ReplayFetch : uint8_t {
        watch,   ///< nothing else is missing; watch it
        waiting, ///< a package is being fetched, or a restart will play it
        refused, ///< it cannot be watched
    };

    /// Offers the packages a replay names, the way Watch does, and remembers
    /// the file to watch once they are in. Watch on either list comes here. A
    /// release the replay matched, in Mods or Replay releases, plays from its
    /// own folder; another release of an installed mod that the list names is
    /// installed beside the one in use. A map pack's release is kept in
    /// Replay releases the same way and mounted for the replay, on the run a
    /// restart starts when the mod or the expansions change.
    ///
    /// @param runtime the runtime
    /// @param relative the file below Recordings
    /// @param file that file
    /// @param replay the replay; its path is the card's selection
    /// @param from the tick Watch from starts at, or none for Watch. A fetch
    ///        keeps it, and a restart to switch content seeks to it.
    /// @return whether to watch now, to wait, or to stop
    ReplayFetch queue_replay_get(
        Runtime& runtime,
        std::string relative,
        const std::filesystem::path& file,
        const oa::data::replays::Replay& replay,
        std::optional<uint32_t> from
    );

    /// Downloads one replay from Core Prime into Recordings, and watches it
    /// when `watch` is set. A download already running for another replay
    /// stays running, and this one waits behind it. A second press for the
    /// replay that is running watches it when the file arrives. Watch of a
    /// replay already saved here plays its file at once, waiting for nothing.
    ///
    /// @param runtime the runtime
    /// @param id the replay's id
    /// @param watch true when the file should be watched once it is saved
    void start_core_download(Runtime& runtime, const std::string& id, bool watch);

    /// Stops the check or the Retry-After the current file is waiting on.
    /// A file queued behind it still runs.
    void cancel_core_download();

    /// Asks the Replays section's worker to read the Recordings folder
    /// again. Files the index already holds unchanged are not opened. The
    /// first read loads the index file first.
    ///
    /// @param runtime the runtime, whose player's folder is read
    void scan_replays(Runtime& runtime);

    /// Takes what the Replays section's worker has read since the last call
    /// into the model: the rows read so far while the folder is read for the
    /// first time, the whole index once a read ends (saving it), and how far
    /// a read has come. Also advances the index pass, one file at a time,
    /// while the Library is open and no match is running. Called on the main
    /// thread.
    ///
    /// @param runtime the runtime
    /// @return true when the model's replays changed
    bool pump_replays(Runtime& runtime);

    /// Selects a replay opened from outside once the folder's read shows it,
    /// on Replays, under the filter that lists it. The request is dropped
    /// when the row is not in the list, so a finished read does not keep
    /// asking.
    void land_opened_replay();

    /// Fills the Replays section's inputs: the rows with their local day and
    /// time and their maps' pictures, the kinds extensions register, today,
    /// how far the folder has been read, how far the index pass has come,
    /// and the recording setting. A row's result and timeline marks are read
    /// from the timeline the pass stored.
    ///
    /// @param runtime the runtime
    /// @param[out] inputs the inputs whose `replays` it fills
    void fill_replay_inputs(Runtime& runtime, oa::ui::library::Inputs& inputs);

    /// Carries out one of the Replays section's actions: WATCH hands the
    /// replay to the game and keeps what the Library shows for its return;
    /// KEEP and KEPT mark the replays in the index and save it; OPEN FOLDER
    /// shows the replay's folder; TURN ON RECORDING turns the setting on;
    /// DELETE REPLAY asks its question, whose Delete calls delete_replays;
    /// EXPORT… opens the dialog, and EXPORT, CHOOSE… and the chooser's rows
    /// write the files or list a folder.
    ///
    /// @param runtime the runtime
    /// @param result what the screen asked for
    /// @return true when the Library closes: WATCH started the replay
    bool replay_action(Runtime& runtime, const oa::ui::library::ScreenResult& result);

    /// Moves replays to the system's trash, where there is one, and takes
    /// them out of the list, the index and the marks. A file the trash
    /// refuses stays, and the card says so.
    ///
    /// @param runtime the runtime
    /// @param folder the Recordings folder
    /// @param paths the replays, relative to it
    void delete_replays(
        Runtime& runtime, const std::filesystem::path& folder, const std::vector<std::string>& paths
    );

    /// Opens Export on one replay, for the viewer's end card as well as the
    /// Library. An empty path opens the dialog with nothing selected.
    ///
    /// @param runtime the runtime
    /// @param path the replay, below Recordings; empty when none is named
    void open_replay_export(Runtime& runtime, std::string path);

    /// Asks for the pictures of the maps of the replays the list shows, and
    /// of the selected one, decoding one each call from the installed map.
    ///
    /// @param runtime the runtime, whose game files are read
    /// @param list the display list the screen shows
    void pump_replay_pictures(Runtime& runtime, const oa::ui::kit::DisplayList& list);

    /// Closes the replay WATCH opened once its match has ended, so that the
    /// replay's hooks are closed once. Where the replay was left is written
    /// into the index first, from the tick sampled while the match ran,
    /// including when a restart opened the replay to switch the mod or the
    /// expansions. When that replay turned expansions on or played another
    /// mod, the end screen stays until the player leaves it, and the player's
    /// own set is put back then.
    ///
    /// @param runtime the runtime
    void end_watched_replay(Runtime& runtime);

    /// Samples the replay being watched, once a frame while its match runs,
    /// and asks for the jump Watch from named, on the first frame the replay
    /// can say where it is. A replay opened after a restart to switch the mod
    /// or the expansions is sampled the same way, and its jump is the tick
    /// kept for that restart. A tick of 0 after one already past the start is
    /// left out: the session's clock is 0 once the match has gone.
    ///
    /// @param runtime the runtime
    void note_watched_replay(Runtime& runtime);

    /// Stops the index pass when one is running. Closing the Library, a
    /// match, Watch and leaving the game all stop it. A pass that is stopped
    /// writes nothing, so the row says Reading… again the next time.
    void stop_index_pass() noexcept;

    /// Tells whether the index pass's process is running.
    ///
    /// @return true while that one process has not exited
    [[nodiscard]] bool index_pass_running() const noexcept;

    /// The index pass's process id.
    ///
    /// @return the id; 0 when none is running, or the system did not name it
    [[nodiscard]] int index_pass_pid() const noexcept;

    /// Tells whether the replay being watched has finished: its hooks say so,
    /// or the tick has reached the index's length.
    ///
    /// @return true when it has finished
    [[nodiscard]] bool watched_replay_finished() const;

    /// Returns where the replay Watch opened stands, as its hooks say.
    ///
    /// @return its status; nothing when none is open or the status cannot be read
    [[nodiscard]] std::optional<RecordingStatus> watched_replay_status() const;

    /// Writes every listed replay as already read, with nothing to show, and
    /// stops the index pass. A check takes the pictures that predate this
    /// pass with no row unread.
    ///
    /// @param runtime the runtime
    void mark_replays_read(Runtime& runtime);

    /// Stores one replay's timeline and stops the index pass. The check uses
    /// this for a card it builds, which the shelf does not show it.
    ///
    /// @param runtime the runtime
    /// @param path the replay, below Recordings
    /// @param text the timeline
    void store_replay_timeline(Runtime& runtime, const std::string& path, std::string text);

    /// Stores a timeline the playback bar's pass wrote, so the next Watch and
    /// the card need no pass. A shelf that is not listed yet is written on disk.
    ///
    /// @param runtime the runtime
    /// @param path the replay, below Recordings
    /// @param text the timeline
    void remember_watched_timeline(Runtime& runtime, const std::string& path, std::string text);

    /// The stamp a replay the background read refused is kept under: the
    /// engine's build, `|`, then what is installed. A replay refused under
    /// another stamp is read again.
    ///
    /// @param runtime the runtime
    /// @return the stamp
    [[nodiscard]] std::string replay_read_stamp(Runtime& runtime);

    /// The timeline the Library holds for one replay, from the shelf or the
    /// index file.
    ///
    /// @param runtime the runtime
    /// @param relative the replay, below Recordings
    /// @return the timeline text; empty when the Library has none
    [[nodiscard]] std::string timeline_of(const Runtime& runtime, const std::string& relative);

    /// Fetches the packages a pressed Get is waiting on, then watches the
    /// replay once they are installed. A press that cannot fetch leaves the
    /// card's sentence and does not watch.
    ///
    /// @param runtime the runtime
    void pump_replay_fetch(Runtime& runtime);

    /// Hands one replay to the extension that plays it, and keeps what the
    /// Library shows for the return. The Library closes when this starts it.
    /// The index pass is stopped first.
    ///
    /// @param runtime the runtime
    /// @param path the replay's path below Recordings
    /// @param from the tick Watch from jumps to once the replay can say
    /// where it is; none starts at the beginning
    /// @return true when the replay started
    bool
    start_replay_watch(Runtime& runtime, const std::string& path, std::optional<uint32_t> from);

    /// Reads a range of one of the game's files, for the pictures of the
    /// replays' maps.
    ///
    /// @param runtime the runtime, whose game files are read
    /// @param path the file inside the game's data
    /// @param offset where the range starts, in bytes
    /// @param out where it is copied; its size is the range's
    /// @return false when fewer bytes are there, or the file cannot be read
    static bool
    read_game_chunk(Runtime& runtime, const char* path, uint32_t offset, std::span<uint8_t> out);

    /// Tells whether the Replays section's worker is reading the folder, or
    /// has read something the model has not taken yet.
    ///
    /// @return true until a read has ended and pump_replays took it
    [[nodiscard]] bool replays_reading();

    /// Tells whether a replay WATCH opened is still open: its match has not
    /// ended and its hooks are not closed yet. A refused WATCH never leaves one.
    ///
    /// @return true while one is open
    [[nodiscard]] bool replays_watching() const;

    /// Asks the worker to search for updates again over the content
    /// service's snapshot now: after a catalogue refresh, an install or a
    /// roll back. The runtime's own feed only.
    ///
    /// @param runtime the runtime
    void look_again(Runtime& runtime);

    /// Builds the model from the feed's inputs, as they are now, and keeps
    /// the update count; the screen lays itself out again at its next tick.
    ///
    /// @param runtime the runtime
    void rebuild(Runtime& runtime);

    /// Marks one installed mutator as checking and hands `start_check`'s
    /// work to the worker. While a check runs, this id waits its turn,
    /// replacing a waiting check of the same mutator, and `start_check` is
    /// called on the main thread when its turn comes. An empty function from
    /// `start_check` marks nothing.
    /// The model is rebuilt so the details say the check is running.
    ///
    /// @param runtime the runtime
    /// @param id the mutator's id
    void begin_mutator_check(Runtime& runtime, std::string_view id);

    /// Hands work already prepared to the worker. While a check runs, this
    /// one waits its turn, replacing a waiting check of the same mutator.
    /// The model is rebuilt when this check starts now.
    ///
    /// @param runtime the runtime
    /// @param prepared the id, the work and the key the job carries
    void enqueue_prepared_check(Runtime& runtime, MutatorCheck prepared);

    /// Takes a check the worker finished, a mutator's or a brain's. A verdict
    /// it gave is kept, on the main thread. A cancelled check is not kept,
    /// and the checks that were waiting are dropped when a match cancelled
    /// this one. Otherwise the oldest waiting check is started. Nothing is
    /// rebuilt here.
    ///
    /// @return true when a check ended, so the caller rebuilds the model
    bool finish_mutator_check();

    /// Marks one installed brain as checking and hands `start_brain_check`'s
    /// work to the worker. While a check runs, this id waits its turn,
    /// replacing a waiting brain check of the same id, and `start_brain_check`
    /// is called on the main thread when its turn comes. An empty function
    /// marks nothing. The model is rebuilt so the details say the check is
    /// running. A brain check shares the worker's one queue with mutator
    /// checks.
    ///
    /// @param runtime the runtime
    /// @param id the brain's id
    void begin_brain_check(Runtime& runtime, std::string_view id);

    /// Asks for the pictures of the rows in view and a few rows beyond each
    /// edge, the selected row's first, and for a registry icon the Registries
    /// tab or a From line is showing. Wakes the worker while any waits.
    /// The runtime's own feed only; nothing while a match runs. A picture
    /// already asked for, held or refused is not asked for again. A map
    /// pack's catalogue preview is asked for the same rows. One picture
    /// cache serves badges, map previews and registry icons.
    ///
    /// @param list the display list the Library shows
    void request_pictures(const oa::ui::kit::DisplayList& list);

    /// Returns the logo the game ships, decoded once from the app icon.
    ///
    /// The visible part of the window icon, so the plates fill the card.
    /// Nothing is fetched. Empty when the icon cannot be decoded, and then
    /// the lettermark stays.
    ///
    /// @return the logo; null when it could not be decoded
    const oa::ui::library::Badge* shipped_logo_badge();

    /// Asks the picture cache for one picture and wakes the worker. Nothing
    /// while a match runs. A picture already asked for, held or refused is
    /// not asked for again.
    ///
    /// @param registry the registry the catalogue names it under
    /// @param url its address, resolved against the host that served the catalogue
    void ask_cached_picture(std::string_view registry, std::string_view url);

    /// Returns a picture the cache has handed over, taking it into `badges`
    /// the first time. The caller gets a copy.
    ///
    /// @param registry the registry it was asked for under
    /// @param url its address, as asked for
    /// @return the picture; nothing while it is not ready
    [[nodiscard]] std::optional<oa::ui::library::Badge>
    cached_picture(std::string_view registry, std::string_view url);

    /// The picture source's known: an entry whose badge and map previews
    /// are held, already asked for or refused.
    ///
    /// @param context the host
    /// @param entry the entry
    /// @return true when nothing of it remains to ask for
    static bool picture_known(void* context, const oa::ui::library::Entry& entry);

    /// The picture source's request: the entry's badge, and a map pack's
    /// catalogue previews. The lead, the selected row, is fetched first.
    ///
    /// @param context the host
    /// @param entry the entry
    /// @param lead the selected row
    static void picture_request(void* context, const oa::ui::library::Entry& entry, bool lead);

    /// The registry-icon source's known: a shipped logo, an empty address,
    /// a picture already held, or one already asked for or refused.
    ///
    /// @param context the host
    /// @param registry the registry
    /// @return true when nothing remains to ask for
    static bool registry_icon_known(void* context, const oa::ui::library::Registry& registry);

    /// The registry-icon source's request. A shipped logo is never asked for.
    ///
    /// @param context the host
    /// @param registry the registry
    static void registry_icon_request(void* context, const oa::ui::library::Registry& registry);

    /// Decodes a few minimaps for the rows this list shows, into `previews`.
    ///
    /// An installed map uses its preview picture, or its terrain file's
    /// minimap. A catalogue picture uses bytes the worker has already handed
    /// over. One terrain file is decoded per call, or a few pictures when
    /// none is waiting, so a frame does not decode every map.
    ///
    /// @param runtime the runtime, whose game palette colours a terrain minimap
    /// @param list the display list the Library shows
    void pump_map_previews(Runtime& runtime, const oa::ui::kit::DisplayList& list);

    /// The runtime's own feed: the Library's inputs (Runtime::library_inputs).
    ///
    /// @param context the runtime
    /// @return the inputs
    static oa::ui::library::Inputs own_inputs(void* context);

    /// The runtime's own feed: what moves whenever the inputs would change
    /// (Runtime::library_feed_generation).
    ///
    /// @param context the runtime
    /// @return the count
    static uint64_t own_generation(void* context);

    /// The runtime's own feed: queues a package (Runtime::queue_download).
    ///
    /// @param context the runtime
    /// @param registry the registry's id
    /// @param key the package's key
    /// @param reason why the player asked
    /// @param[out] why why it was not queued; may be null
    /// @return the queue item; nothing when it was refused
    static std::optional<uint64_t> own_enqueue(
        void* context,
        std::string_view registry,
        std::string_view key,
        content::DownloadReason reason,
        std::string* why
    );

    /// The runtime's own feed: cancels the latest download of a package that
    /// has not ended.
    ///
    /// @param context the runtime
    /// @param registry the registry's id
    /// @param key the package's key
    static void own_cancel(void* context, std::string_view registry, std::string_view key);

    /// The runtime's own feed: queues the latest failed or cancelled
    /// download of a package again.
    ///
    /// @param context the runtime
    /// @param registry the registry's id
    /// @param key the package's key
    static void own_retry(void* context, std::string_view registry, std::string_view key);

    /// The runtime's own feed: whether a registry is built in, from the
    /// content service's snapshot: its origin is built-in, as the inputs'
    /// Registry::built_in says it.
    ///
    /// @param context the runtime
    /// @param registry the registry's id
    /// @return true for a registry that ships with the game
    static bool own_built_in(void* context, std::string_view registry);

    /// The runtime's own feed: the verdict the file holds for an installed
    /// mutator with its default options, prerequisites included. A list that
    /// cannot be resolved remembers nothing.
    ///
    /// @param context the runtime
    /// @param id the mutator's id
    /// @return the stored record, or nothing
    static std::optional<oa::data::mutators::VerdictRecord>
    own_remembered_verdict(void* context, std::string_view id);

    /// The runtime's own feed: prepares a dry run of an installed mutator
    /// with its default options and returns the work the Library's worker
    /// runs. An empty function means the list cannot be resolved, or a match
    /// is in the way. The work calls `run_dry_run` and touches no runtime.
    ///
    /// @param context the runtime
    /// @param id the mutator's id
    /// @return the work, or an empty function
    static std::function<std::optional<oa::data::mutators::VerdictRecord>(const std::atomic<bool>&)>
    own_start_check(void* context, std::string_view id);

    /// The runtime's own feed: keeps a verdict the worker found, under the
    /// key the job carried, and moves the picker's generation on.
    ///
    /// @param context the runtime
    /// @param id the mutator's id
    /// @param record the verdict
    static void own_keep_verdict(
        void* context, std::string_view id, const oa::data::mutators::VerdictRecord& record
    );

    /// The runtime's own feed: the verdict remembered this run for an
    /// installed brain against the game being played. A brain that is not
    /// installed, or a verdict for another version, package or mod,
    /// remembers nothing. Nothing is read from disk.
    ///
    /// @param context the runtime
    /// @param id the brain's id
    /// @return the verdict, or nothing
    static std::optional<oa::ui::library::Verdict>
    own_remembered_brain_verdict(void* context, std::string_view id);

    /// The runtime's own feed: gathers the game's facts on the main thread
    /// and returns the work the Library's worker runs. The work loads the
    /// brain and runs fits, and touches no runtime. An empty function means
    /// the brain is not installed. The work calls `check_brain` and does not
    /// call start, and it does not seat the brain.
    ///
    /// @param context the runtime
    /// @param id the brain's id
    /// @return the work, or an empty function
    static std::function<std::optional<oa::ui::library::Verdict>(const std::atomic<bool>&)>
    own_start_brain_check(void* context, std::string_view id);

    /// The runtime's own feed: keeps a brain verdict the worker found, under
    /// the key the job carried, for this run only.
    ///
    /// @param context the runtime
    /// @param id the brain's id
    /// @param verdict the verdict
    static void own_keep_brain_verdict(
        void* context, std::string_view id, const oa::ui::library::Verdict& verdict
    );

    /// The runtime's own feed: whether the worker has listed the installed
    /// packages since the run began.
    ///
    /// @param context the runtime
    /// @return true once a search has run
    static bool own_installed_listed(void* context);

    /// The key a brain check is about now: the installed copy's id, version
    /// and package SHA-256, and the played mod's id and version. Nothing
    /// when that brain is not installed. The worker's listing is used once
    /// a search has run; otherwise the Brains folder is listed here.
    ///
    /// @param runtime the runtime
    /// @param id the brain's id
    /// @return the key, or nothing
    [[nodiscard]] std::optional<BrainVerdictKey>
    brain_verdict_key(Runtime& runtime, std::string_view id);

    /// The list a check is about: the mutator's prerequisites, then the
    /// mutator. Members named in `on` take those options. A cycle, or a
    /// prerequisite that is not installed, returns nothing. The listing is
    /// the one the caller already made; this does not list the folder again.
    ///
    /// @param listing the installed mutators
    /// @param id the mutator's id
    /// @param on the On mutators, each with the options it is shown with
    /// @param digests the folder digests kept so far; null makes each afresh
    /// @return the list, or nothing when it cannot be resolved
    [[nodiscard]] static std::optional<std::vector<oa::data::mutators::ResolvedMutator>>
    resolve_shown_list(
        const oa::data::mutator_library::Listing& listing,
        std::string_view id,
        std::span<const MutatorCheckChoice> on,
        oa::data::mutators::FolderDigests* digests = nullptr
    );

    /// The remembered verdict for this list, from the cache or `stored`.
    /// The mod digest was computed once for the rebuild. A miss stores the
    /// file's answer, including none. This does not prepare a dry run.
    ///
    /// @param runtime the runtime
    /// @param list the mutators, prerequisites included
    /// @param mod_digest the running mod's key
    /// @param stored the verdict file, already read
    /// @return the stored record, or nothing
    [[nodiscard]] static std::optional<oa::data::mutators::VerdictRecord> verdict_for(
        Runtime& runtime,
        std::span<const oa::data::mutators::ResolvedMutator> list,
        const oa::base::sha256::Digest& mod_digest,
        std::span<const oa::data::mutators::RememberedVerdict> stored
    );

    /// The remembered verdict for a key, from the cache or `stored`. A miss
    /// stores the file's answer, including none.
    ///
    /// @param runtime the runtime
    /// @param key the list's key
    /// @param stored the verdict file, already read
    /// @return the stored record, or nothing
    [[nodiscard]] static std::optional<oa::data::mutators::VerdictRecord> verdict_for_key(
        Runtime& runtime,
        const oa::data::mutators::VerdictKey& key,
        std::span<const oa::data::mutators::RememberedVerdict> stored
    );

    /// Keeps the pass, or makes it again: the listing is taken again, the
    /// worker's from its last search for the runtime's own feed or a new one
    /// for any other, and the verdict file read, when a search finished or
    /// the installed mutators changed since; the rows' keys are made again
    /// when the mod key or the clash mode changed too. A later call in the
    /// same rebuild does nothing, so a rebuild that changes none of those
    /// lists nothing and reads no package.
    ///
    /// @param runtime the runtime
    void ensure_shown_pass(Runtime& runtime);

    /// Prepares a dry run of one mutator with default options and leaves the
    /// key on `prepared_key`. An empty function means it cannot start.
    ///
    /// @param runtime the runtime
    /// @param id the mutator's id
    /// @return the work the worker runs, or an empty function
    [[nodiscard]] static std::function<
        std::optional<oa::data::mutators::VerdictRecord>(const std::atomic<bool>&)>
    start_default_check(Runtime& runtime, std::string_view id);

    /// Keeps the verdict `delivered_key` names. A cancelled verdict is not kept.
    ///
    /// @param runtime the runtime
    /// @param record the verdict
    static void keep_delivered(Runtime& runtime, const oa::data::mutators::VerdictRecord& record);

    /// The work a worker runs for one prepared job: `run_dry_run`, then the
    /// line a dry run logs. The function captures the job by value and
    /// touches no runtime.
    ///
    /// @param job the prepared run
    /// @param id the mutator's id, as the log line names it
    /// @return the work
    [[nodiscard]] static std::function<
        std::optional<oa::data::mutators::VerdictRecord>(const std::atomic<bool>&)>
    dry_run_work(oa::data::mutators::DryRunJob job, std::string id);

  private:

    /// Queues a check behind the running one, in place of a waiting check
    /// of the same id and kind. The caller holds `work.mutex`.
    ///
    /// @param waiting the check
    void wait_turn(MutatorCheck waiting);

    /// Puts one check on the worker. The caller rebuilds the model.
    ///
    /// @param prepared the id, the work and the key
    /// @return false when the worker could not start, and the check is then dropped
    bool hand_to_worker(MutatorCheck prepared);

    /// Opens Export on the replays named, or on an empty offer. The dialog
    /// opens before anything is read. A replay that cannot be read is marked
    /// on the dialog, and is not offered as a write that failed.
    ///
    /// @param runtime the runtime
    /// @param paths the replays, below Recordings
    void begin_export(Runtime& runtime, std::vector<std::string> paths);

    /// Services an export: takes a measurement, then writes the next chunk
    /// after the hold. Closing the dialog drops the partial file and keeps
    /// what was already renamed into place.
    ///
    /// @param runtime the runtime
    /// @return true when the dialog changed
    bool step_replay_export(Runtime& runtime);

    /// Lists a folder in Export's chooser. A path that is not a directory
    /// lists Downloads, or the player's own folder when the system names none.
    ///
    /// @param runtime the runtime
    /// @param folder the folder to list; empty lists Downloads
    void open_export_listing(Runtime& runtime, const std::filesystem::path& folder);

    /// Starts writing the dialog's files from the bytes already measured.
    /// The first chunk waits two pumps. A format that is not held yet is
    /// measured again, and files already written are left where they are.
    void start_export_job();
};

/// Returns where a queued download stands, as the Library's queue line says it.
///
/// @param state the queue's state
/// @return the phase; nothing for a cancelled item, which the lists leave out
inline std::optional<oa::ui::library::QueueItem::Phase>
phase_of(content::DownloadState state) noexcept {
    using Phase = oa::ui::library::QueueItem::Phase;
    switch (state) {
    case content::DownloadState::waiting:
    case content::DownloadState::asking:
    case content::DownloadState::challenge:
    case content::DownloadState::paused_for_match:
        return Phase::waiting;
    case content::DownloadState::downloading:
        return Phase::downloading;
    case content::DownloadState::verifying:
        return Phase::verifying;
    case content::DownloadState::handing_over:
    case content::DownloadState::installing:
        return Phase::installing;
    case content::DownloadState::failed:
        return Phase::failed;
    case content::DownloadState::done:
        return Phase::installed;
    case content::DownloadState::cancelled:
        return std::nullopt;
    }
    return std::nullopt;
}

/// Copies a mutator manifest's facts. Names stay empty for the caller to fill.
///
/// @param manifest the installed manifest
/// @return the facts
inline oa::ui::library::MutatorFacts facts_of(const oa::formats::oamut::Manifest& manifest) {
    oa::ui::library::MutatorFacts facts;
    facts.tags = manifest.tags;
    for (const oa::formats::oamut::Condition& condition : manifest.works_with) {
        oa::ui::library::WorksWith item;
        item.id = condition.id;
        item.range = condition.range_text;
        facts.works_with.push_back(std::move(item));
    }
    for (const oa::formats::oamut::Condition& condition : manifest.requires_mutators) {
        oa::ui::library::Prerequisite need;
        need.id = condition.id;
        need.range = condition.range_text;
        facts.needs.push_back(std::move(need));
    }
    for (const oa::formats::oamut::Condition& condition : manifest.conflicts_with)
        facts.conflicts.push_back(condition.id);
    for (const oa::formats::oamut::Layer layer : manifest.layers)
        facts.layers.emplace_back(oa::formats::oamut::layer_name(layer));
    for (const oa::formats::oamut::Option& option : manifest.options) {
        oa::ui::library::OptionLine line;
        line.label = option.label;
        if (!option.value_labels.empty())
            line.values = option.value_labels;
        else
            for (const oa::formats::oamut::ChoiceValue& value : option.values)
                line.values.push_back(value.text);
        facts.options.push_back(std::move(line));
    }
    return facts;
}

/// Copies a catalogue mutator's facts. Names stay empty for the caller to fill.
///
/// @param package the catalogue entry
/// @return the facts
inline oa::ui::library::MutatorFacts facts_of(const oa::data::catalogue::Package& package) {
    oa::ui::library::MutatorFacts facts;
    facts.tags = package.tags;
    for (const std::string& written : package.works_with) {
        const std::optional<oa::formats::oamut::Condition> condition =
            oa::formats::oamut::parse_condition(written);
        if (!condition)
            continue;
        oa::ui::library::WorksWith item;
        item.id = condition->id;
        item.range = condition->range_text;
        facts.works_with.push_back(std::move(item));
    }
    for (const oa::data::catalogue::MutatorRequirement& requirement : package.requires_mutators) {
        oa::ui::library::Prerequisite need;
        need.id = requirement.id;
        need.range = requirement.range_text;
        facts.needs.push_back(std::move(need));
    }
    for (const oa::data::catalogue::MutatorRequirement& requirement : package.conflicts_with)
        facts.conflicts.push_back(requirement.id);
    for (const oa::formats::oamut::Layer layer : package.layers)
        facts.layers.emplace_back(oa::formats::oamut::layer_name(layer));
    for (const oa::data::catalogue::OptionSummary& option : package.options) {
        oa::ui::library::OptionLine line;
        line.label = option.label;
        if (!option.value_labels.empty())
            line.values = option.value_labels;
        else
            for (const oa::data::catalogue::ChoiceValueText& value : option.values)
                line.values.push_back(value.text);
        facts.options.push_back(std::move(line));
    }
    return facts;
}

/// Maps a manifest difficulty onto the Library's, in the same order.
///
/// @param difficulty the manifest's difficulty
/// @return the Library's
inline oa::ui::library::BrainDifficulty
brain_difficulty_of(oa::formats::oabrain::Difficulty difficulty) noexcept {
    switch (difficulty) {
    case oa::formats::oabrain::Difficulty::easy:
        return oa::ui::library::BrainDifficulty::easy;
    case oa::formats::oabrain::Difficulty::medium:
        return oa::ui::library::BrainDifficulty::medium;
    case oa::formats::oabrain::Difficulty::hard:
        return oa::ui::library::BrainDifficulty::hard;
    }
    return oa::ui::library::BrainDifficulty::easy;
}

/// Copies an installed brain's facts. Names stay empty for the caller to fill.
///
/// @param manifest the installed manifest
/// @param network_bytes the networks' files, in bytes, already measured
/// @return the facts
inline oa::ui::library::BrainFacts
brain_facts_of(const oa::formats::oabrain::Manifest& manifest, uint64_t network_bytes) {
    oa::ui::library::BrainFacts facts;
    facts.tags = manifest.tags;
    for (const oa::formats::oabrain::Level& level : manifest.levels) {
        oa::ui::library::BrainLevel line;
        line.id = level.id;
        line.name = level.name;
        line.difficulty = brain_difficulty_of(level.difficulty);
        facts.levels.push_back(std::move(line));
    }
    for (const oa::formats::oamut::Condition& condition : manifest.works_with) {
        oa::ui::library::WorksWith item;
        item.id = condition.id;
        item.range = condition.range_text;
        facts.works_with.push_back(std::move(item));
    }
    facts.requires_engine = manifest.requires_engine;
    facts.requires_expansions = manifest.requires_expansions;
    facts.full_awareness = manifest.full_awareness;
    facts.network_bytes = network_bytes;
    return facts;
}

/// Copies a catalogue brain's facts. Names stay empty for the caller to fill.
///
/// @param package the catalogue entry
/// @return the facts
inline oa::ui::library::BrainFacts brain_facts_of(const oa::data::catalogue::Package& package) {
    oa::ui::library::BrainFacts facts;
    facts.tags = package.tags;
    for (const oa::data::catalogue::BrainLevel& level : package.levels) {
        oa::ui::library::BrainLevel line;
        line.id = level.id;
        line.name = level.name;
        line.difficulty = brain_difficulty_of(level.difficulty);
        facts.levels.push_back(std::move(line));
    }
    for (const std::string& written : package.works_with) {
        const std::optional<oa::formats::oamut::Condition> condition =
            oa::formats::oamut::parse_condition(written);
        if (!condition)
            continue;
        oa::ui::library::WorksWith item;
        item.id = condition->id;
        item.range = condition->range_text;
        facts.works_with.push_back(std::move(item));
    }
    facts.requires_engine = package.requires_engine_text;
    facts.requires_expansions = package.required_expansions;
    facts.full_awareness = package.full_awareness;
    facts.network_bytes = package.network_bytes;
    return facts;
}

/// Returns the Library's tab a tab of the settings dialog names.
///
/// @param tab the dialog's tab (Dialog::library_tab)
/// @return the Library's
[[nodiscard]] oa::ui::library::Tab library_tab_of(oa::ui::engine_settings::LibraryTab tab) noexcept;

} // namespace oa::app
