// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's runtime bindings for the shared expansion checks.
#pragma once

#include "oa/app/shell/expansion_entry.hpp"

#include <cstddef>
#include <optional>

namespace oa::data::languages {
struct Language;
}

namespace oa::app {

class Runtime;

/// Where one entry into an expansion stands.
enum class ExpansionEntryStep : uint8_t {
    ready,           ///< the expansion is on, and the caller may open it
    waiting,         ///< a check or a download is still running
    asking,          ///< the update question is waiting for an answer
    mod_asking,      ///< a question about switching a mod off is waiting
    files_asking,    ///< a game file needs repair
    stayed,          ///< the player stayed on the menu
    failed,          ///< the entry stopped, and the notice says why
    services_asking, ///< the question about the online features is waiting
    retry_asking,    ///< the update check failed, and Try again is waiting
    updating,        ///< the newer Open Annihilation is downloading
    restarting,      ///< the run ends, and the next one enters on its own
};

/// What an entry is doing now.
///
/// The flags say which checks ran. A flag left clear means that check was
/// not performed, and a caller must not describe it as done.
struct ExpansionEntryStatus {
    ExpansionEntryStep step{ExpansionEntryStep::waiting}; ///< where it stands
    std::string notice{};       ///< the question, the progress line or the failure
    bool services_known{false}; ///< the update and catalogue settings were read
    bool services_on{false};    ///< update and catalogue checks are not both off
    bool files_known{false};    ///< the start's game-files check was read
    /// The first file of another bundle that differs. Empty when none does.
    std::string mismatched_file{};
    /// Files the check named as matching. Empty when the check only reports
    /// that nothing differed.
    std::vector<std::string> matched_files{};
    bool feed_known{false};        ///< a check of the update feed produced a result
    bool feed_failed{false};       ///< that check failed
    bool update_offered{false};    ///< the feed offers a newer release
    std::string offered_version{}; ///< the offered release's version text
    /// A quiet run went on without the update. A player never does.
    bool update_declined{false};
    std::string running_version{}; ///< this build's version text
    bool extension_known{false};   ///< the catalogue's package was considered
    /// The fetch's percent, 0 to 100. -1 when no fetch is showing.
    int32_t extension_percent{-1};
    bool extension_installed{false}; ///< this entry downloaded and installed it
    bool extension_current{false};   ///< the installed package matches the catalogue
    std::string extension_version{}; ///< the catalogue package's version
    int64_t extension_release{0};    ///< the catalogue package's release; 0 when unknown
    /// Set when this entry installed the package, which must be in use
    /// before the expansion opens. The caller restarts the run once
    /// (restart_expansion_entry), and the next run reads it from its start.
    bool extension_new{false};
    /// The entry stopped before any later check. Nothing was contacted after.
    bool stopped{false};
};

/// The mod switched off for an entry, kept without a mod's own prefix.
inline constexpr std::string_view kExpansionSwitchedFolder =
    "open-annihilation.expansion.switched-folder";

/// The name that question showed, kept beside the folder.
inline constexpr std::string_view kExpansionSwitchedName =
    "open-annihilation.expansion.switched-name";

/// One request to enter on the next run. Cleared the moment it is taken.
inline constexpr std::string_view kExpansionEnterOnce = "open-annihilation.expansion.enter-once";

/// Starts an entry: the update check, then the package when it is not
/// already in the game folder.
///
/// A call while a check or a download from this entry is running does
/// nothing. The sentences in `ask` are shown as given.
///
/// @param runtime the running game
/// @param ask the package and the sentences
void begin_expansion_entry(Runtime& runtime, const ExpansionEntryAsk& ask);

/// Moves an entry on by one step.
///
/// @param runtime the running game
/// @return where the entry stands
[[nodiscard]] ExpansionEntryStatus advance_expansion_entry(Runtime& runtime);

/// Answers the update question.
///
/// Update downloads the offered release where this copy installs it in
/// place, saves the one-shot entry, and installs it and starts the game
/// again once it is ready, so the next run enters. Where the release is
/// only offered on its page, Update opens the page and the entry stops.
/// Cancel stays on the menu. No answer enters on the older version. A call
/// while that question is not open does nothing.
///
/// @param runtime the running game
/// @param take_update true for Update, false for Cancel
void answer_expansion_entry(Runtime& runtime, bool take_update);

/// Ends the run so the next one enters, once the entry found the newly
/// installed package not in use.
///
/// The one-shot entry is saved first. An entry a restart already carried
/// stops with the notice instead, so a run never restarts twice.
///
/// @param runtime the running game
/// @param notice the sentence shown when the run will not restart
void restart_expansion_entry(Runtime& runtime, const std::string& notice);

/// Reports whether an entry is in the middle of a check or a download.
///
/// @param runtime the running game
/// @return true while a new entry would be ignored
[[nodiscard]] bool expansion_entry_busy(const Runtime& runtime);

/// Tells a running entry whether to draw its fetch on the caller's screen.
///
/// @param runtime the running game
/// @param on_screen true to leave the menu question closed
void expansion_entry_show_on_screen(Runtime& runtime, bool on_screen);

/// Returns the language the game shows its text in.
///
/// @param runtime the running game
/// @return the language; English before the language has started
[[nodiscard]] const oa::data::languages::Language& expansion_entry_language(const Runtime& runtime);

/// Asks whether to switch a remembered mod back on.
///
/// A call while an entry is busy does nothing. The sentences are already
/// translated. Switch on is the first button. Not now is the second.
///
/// @param runtime the running game
/// @param question the sentence
/// @param on_label the button that switches the mod on
/// @param later_label the button that leaves it off
void ask_remembered_mod(
    Runtime& runtime,
    const std::string& question,
    const std::string& on_label,
    const std::string& later_label
);

/// Reports whether the remembered-mod question is open.
///
/// @param runtime the running game
/// @return true while that question is waiting
[[nodiscard]] bool remembered_mod_question_open(const Runtime& runtime);

/// Answers the remembered-mod question.
///
/// Switch on is true. Not now is false. Either answer forgets the remembered
/// mod. A call while that question is not open does nothing.
///
/// @param runtime the running game
/// @param switch_on true to switch the remembered mod on
void answer_remembered_mod(Runtime& runtime, bool switch_on);

/// Reports whether the question about switching a mod off is open.
///
/// @param runtime the running game
/// @return true while that question is waiting
[[nodiscard]] bool expansion_mod_question_open(const Runtime& runtime);

/// Answers the question about switching a mod off.
///
/// The first button switches it off. Cancel keeps it. A call while that
/// question is not open does nothing.
///
/// @param runtime the running game
/// @param switch_off true to switch the mod off and enter
void answer_expansion_mod_question(Runtime& runtime, bool switch_off);

/// The mod a run is playing, for an entry that may switch it off.
struct ActiveMod {
    bool active{false};         ///< a mod profile or a mod folder is on
    bool has_profile{false};    ///< that mod has a profile
    std::string profile_id{};   ///< the profile's id; empty with no profile
    std::string profile_name{}; ///< the profile's name; empty with no profile
    /// The mod folder, as UTF-8. Empty when no mod is playing.
    std::string folder{};
};

/// A file of Open Annihilation's own copy that is not Total Annihilation's.
struct StockFileProblem {
    std::string file{};   ///< the file's name; empty when every file is known
    std::string folder{}; ///< the folder it is in, as UTF-8
};

/// Reads the first file of the played copy that keeps a battle out of the
/// Boneyards: a stray archive in a bundle's folder, or a file of the base
/// game or a rule-changing expansion that is not a known hash. Only Open
/// Annihilation's own copy is read here; a game folder that is not that
/// copy was checked when the player entered.
///
/// @param runtime the running game
/// @return the file; empty when every file is known
[[nodiscard]] StockFileProblem stock_file_problem(const Runtime& runtime);

/// Reads the mod a run is playing.
///
/// @param runtime the running game
/// @return the mod; inactive when none is playing
[[nodiscard]] ActiveMod active_mod(const Runtime& runtime);

/// Stores one preference under its own key, with no mod prefix.
///
/// An empty value removes the key.
///
/// @param runtime the running game
/// @param key the key
/// @param value the value; empty removes the key
void keep_expansion_preference(Runtime& runtime, std::string_view key, std::string_view value);

/// Reads one preference stored under its own key, with no mod prefix.
///
/// @param runtime the running game
/// @param key the key
/// @return the value; nothing when the key is missing or empty
[[nodiscard]] std::optional<std::string>
expansion_preference(const Runtime& runtime, std::string_view key);

/// Switches to a mod folder, or to no mod when `folder` is empty.
///
/// @param runtime the running game
/// @param folder the mod folder, as UTF-8; empty for no mod
/// @param[out] refusal why it cannot be played, in a few words
/// @return true when the run ends to play it
bool switch_active_mod(Runtime& runtime, std::string_view folder, std::string& refusal);

/// Reports whether the run will start again.
///
/// @param runtime the running game
/// @return true after a switch asked the run to end
[[nodiscard]] bool expansion_will_restart(const Runtime& runtime) noexcept;

/// Saves the preferences.
///
/// @param runtime the running game
void save_expansion_preferences(Runtime& runtime);

/// Ends the run.
///
/// @param runtime the running game
void end_expansion_run(Runtime& runtime);

/// How many mutators a launch would carry.
///
/// The room's list and the running match's applied loadout, saturating at
/// the largest 32-bit count. The run's own pick is not counted.
///
/// @param runtime the running game
/// @return the count
[[nodiscard]] uint32_t active_mutator_count(const Runtime& runtime);

/// How many mutators a match carries.
///
/// The room's list plus the running match's applied loadout. The run's own
/// pick is not an argument, so a pick left over from a skirmish or from the
/// command line does not count.
///
/// @param room how many mutators the room's list names
/// @param applied how many the running match has applied
/// @return the count, saturating at the largest 32-bit value
[[nodiscard]] inline uint32_t
carried_mutator_count(std::size_t room, std::size_t applied) noexcept {
    constexpr std::size_t most = static_cast<std::size_t>(0xffffffffu);
    if (room >= most || applied >= most - room)
        return 0xffffffffu;
    return static_cast<uint32_t>(room + applied);
}

} // namespace oa::app
