// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether the data a game is playing is one the Boneyards launches and
// reports: plain 3.1c, Core Contingency and Battle Tactics, and the
// Boneyards' own files. Those share one simulation. Another mod, mutators,
// or a Developer Mode change to the simulation, does not.
#pragma once

#include "oa/data/mod_profile.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace oa::app {

/// The sentence a refused launch or report shows. 3.1c has no sentence of
/// its own for this.
inline constexpr const char* kBoneyardsDataRefusal =
    "The Boneyards launches and reports games only on 3.1c, Core Contingency and Battle Tactics. "
    "Switch your mod off to play in the Boneyards.";

/// The sentence a launch or report refused for mutators shows.
inline constexpr const char* kBoneyardsMutatorRefusal =
    "The Boneyards launches and reports games only without mutators. Turn the mutators off to "
    "play in the Boneyards.";

/// The sentence a launch or report refused for a Developer Mode change to
/// the simulation shows.
inline constexpr const char* kBoneyardsDeveloperRefusal =
    "Developer Mode changes the game's rules. The Boneyards launches and reports games only on "
    "3.1c's rules. Turn Developer Mode off in Settings › Developer to play in the Boneyards.";

/// The sentence a report refused for Enhanced Mode shows.
inline constexpr const char* kBoneyardsEnhancedRefusal =
    "This game plays Enhanced Mode. The Boneyards reports games only on 3.1c's rules.";

/// What a verdict is for.
enum class DataUse {
    /// A battle about to launch: its room opens with Enhanced Mode Off.
    launch,
    /// A game being reported, on the rules it plays.
    report,
};

/// What is known about the data the game is playing, before it is judged.
struct DataFacts {
    /// The profile's text; empty when the game plays without one.
    std::string profile_text{};
    /// The profile's name, for its diagnostics; empty when there is none.
    std::string profile_name{};
    /// Developer Mode is on, so `options.overrides` are in play. Ignored when
    /// `run_sim_hash` is set: the engine's hash already includes those overrides.
    bool developer_mode{};
    /// The simulation cannot be confirmed: the engine's hash could not be
    /// read, or a profile supplied here cannot be read.
    bool unreadable{};
    /// Settings the profile binds, and Developer Mode's overrides while it is on.
    /// Ignored when `run_sim_hash` is set.
    oa::data::mod_profile::ResolveOptions options{};
    /// The simulation hash of the profile the game already resolved, before
    /// Developer Mode's overrides. Set only for that profile; a game without
    /// one leaves it empty. Used only while `options.overrides` is empty and
    /// `run_sim_hash` is empty.
    std::optional<oa::base::sha256::Digest> shipped_sim_hash{};
    /// The simulation hash the run plays under, from the engine's
    /// simulation_hash: 64 lower-case hexadecimal digits. When set, and no
    /// foreign mod or mutator was already refused, equal to the plain 3.1c
    /// hash is allowed and any other value is refused. Empty leaves that
    /// part of the decision to the profile and the overrides, which the
    /// tests supply directly. A matching hash does not allow a foreign mod
    /// or a mutator.
    std::string run_sim_hash{};
    /// The simulation hash the run plays under with Enhanced Mode Off, from
    /// the engine's simulation_hash_enhanced_off: the rules a Boneyards battle
    /// room opens with. Empty takes `run_sim_hash` for it.
    std::string run_sim_hash_enhanced_off{};
    /// The profile's id. Empty when none was named here; an id in
    /// `profile_text` is read then. `boneyards` is the Boneyards' own profile.
    std::string profile_id{};
    /// A mod folder is playing and it has no profile. A folder whose profile
    /// id is `boneyards` is the Boneyards' own and leaves this clear.
    bool mod_folder{false};
    /// Mutators the match would carry. Any number above zero is refused.
    uint32_t mutator_count{0};
    /// A file of the played copy that is not Total Annihilation's: a stray
    /// archive in a bundle's folder, or a file that is not a known hash.
    /// Empty when every file is known. Anything here is refused, and the
    /// refusal names it.
    std::string stock_file{};
    /// The folder `stock_file` is in.
    std::string stock_folder{};
};

/// Whether the Boneyards may launch and report on these facts.
struct DataVerdict {
    /// True for plain 3.1c data, including Core Contingency, Battle Tactics
    /// and the Boneyards' own files.
    bool allowed{true};
    /// The refusal the player is shown; null when the data is allowed.
    /// Static storage when set; a refusal that names a file stays until
    /// the next verdict.
    const char* message{};
};

/// Judges the data a game is playing.
///
/// Allowed when its simulation hash is the plain 3.1c one and no foreign mod
/// or mutator is in the match. A profile other than the Boneyards' own, a
/// mod folder with no profile, and any mutator are refused even when the
/// hash matches. When `run_sim_hash` is set, that is the hash the engine
/// reports for the run, including every Developer Mode override that changes
/// the simulation. Otherwise a game without a profile and without a
/// Developer Mode override plays that simulation, and so do Core Contingency
/// and Battle Tactics, which add no profile. The Boneyards' own profile is
/// allowed while it changes no simulation data. Developer Mode's overrides
/// count only while Developer Mode is on; a display change stays allowed.
/// Unreadable facts are refused. A file of the played copy that is not
/// Total Annihilation's (DataFacts::stock_file) is refused first, with a
/// sentence that names it and its folder.
///
/// A launch is judged on the engine's hash with Enhanced Mode Off
/// (DataFacts::run_sim_hash_enhanced_off), since a Boneyards battle room
/// opens Off; a report is judged on the rules the game plays. When the
/// engine's hash is set and neither a mod nor a mutator is refused, a hash
/// that differs without Enhanced Mode is Developer Mode's change and is
/// refused with kBoneyardsDeveloperRefusal, and one that differs only with
/// it is refused with kBoneyardsEnhancedRefusal.
///
/// @param facts what is known about the data
/// @param use a launch or a report
/// @return the verdict; `message` is kBoneyardsMutatorRefusal for mutators,
///         kBoneyardsDeveloperRefusal or kBoneyardsEnhancedRefusal as above,
///         and kBoneyardsDataRefusal when refused for a mod or the simulation
///         otherwise, each in the player's language
[[nodiscard]] DataVerdict
boneyards_data_verdict(const DataFacts& facts, DataUse use = DataUse::report);

/// Reads the facts of the running game. Null answers as plain 3.1c, which is allowed.
using DataFactsSource = DataFacts (*)(void* context);

/// Installs what the launch and the report read. A null source is plain 3.1c.
///
/// @param source the reader; null for none
/// @param context passed to `source`
void boneyards_set_data_facts_source(DataFactsSource source, void* context) noexcept;

/// Judges the facts the installed source reads now.
///
/// @param use a launch or a report
/// @return the verdict; allowed when no source is installed
[[nodiscard]] DataVerdict boneyards_current_data_verdict(DataUse use = DataUse::report);

/// Returns the sentence a refused launch or report shows.
///
/// @return kBoneyardsDataRefusal
[[nodiscard]] const char* boneyards_data_refusal_message() noexcept;

} // namespace oa::app
