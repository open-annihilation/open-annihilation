// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/oakeys/manifest.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/layout.hpp"
#include "oa/ui/library/facts.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/mod_questions.hpp"
#include "oa/ui/library/uninstall.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::content {

class PackageArrivals;
struct PackageRemoval;

/// Returns where a queued download stands, as the Library's queue line says it.
///
/// @param state the queue's state
/// @return the phase, absent for a cancelled download
[[nodiscard]] std::optional<ui::library::QueueItem::Phase> phase_of(DownloadState state) noexcept;

/// Returns the registry of a snapshot that has an id: the built-in one,
/// never an added registry that conflicts with it.
///
/// @param snapshot the content service's snapshot
/// @param registry the registry's id
/// @return the registry; null when the snapshot has none of that id
[[nodiscard]] const RegistryView*
registry_view(const Snapshot& snapshot, std::string_view registry);

/// Adds the catalogue listings and the expansion chooser's entries in order.
///
/// @param[in,out] inputs the Library's lists
/// @param snapshot the catalogue for this game
/// @param describe fills a listing's details and pictures, never called for
///     an expansion, installer or missing package
void append_library_listings(
    ui::library::Inputs& inputs,
    const Snapshot& snapshot,
    const std::function<void(ui::library::Listing&, const Entry&)>& describe
);

/// Adds a download to the Library's queue, leaving out demos and cancelled downloads.
///
/// @param[in,out] inputs the Library's lists
/// @param queued the download
/// @param snapshot the catalogues to look up the version in, null when unavailable
/// @param[in,out] finished_scans first installed-data reading for each completed download
/// @param look_up the Library's words, null for English
void append_library_download(
    ui::library::Inputs& inputs,
    const DownloadView& queued,
    const Snapshot* snapshot,
    std::map<uint64_t, uint64_t>& finished_scans,
    LookUp look_up
);

/// The Library kind of a package kind's name.
///
/// @param name the kind's name, such as oamod
/// @return the kind, or nothing for a kind the Library does not list
[[nodiscard]] inline std::optional<ui::library::Kind> library_kind(std::string_view name) noexcept {
    using ui::library::Kind;
    if (name == "oamod")
        return Kind::mod;
    if (name == "oamap")
        return Kind::map_pack;
    if (name == "oalang")
        return Kind::language;
    if (name == "oamut")
        return Kind::mutator;
    if (name == "oabrain")
        return Kind::brain;
    if (name == "oakeys")
        return Kind::key_layout;
    if (name == "oagfx")
        return Kind::graphics_pack;
    if (name == "oashader")
        return Kind::shader;
    return std::nullopt;
}

/// The package kind's name for a Library kind.
///
/// @param kind the Library kind
/// @return oamod, oamap, and the others; empty when the kind has none
[[nodiscard]] inline std::string_view package_kind_name(ui::library::Kind kind) noexcept {
    using ui::library::Kind;
    switch (kind) {
    case Kind::mod:
        return "oamod";
    case Kind::map_pack:
        return "oamap";
    case Kind::language:
        return "oalang";
    case Kind::mutator:
        return "oamut";
    case Kind::brain:
        return "oabrain";
    case Kind::key_layout:
        return "oakeys";
    case Kind::graphics_pack:
        return "oagfx";
    case Kind::shader:
        return "oashader";
    }
    return {};
}

/// Copies one installed package's fields onto a Library row.
///
/// The caller sets the catalogue fields, the rules and the badge after this.
/// `author` is already the name to show: a caller that hides an unknown
/// author passes an empty name.
///
/// @param[out] shown the row
/// @param kind the Library kind
/// @param key the row's key
/// @param package the installed package
/// @param author the author's name; empty when none is shown
/// @param playing true when this mod is the one being played
void copy_installed_row(
    ui::library::Installed& shown,
    ui::library::Kind kind,
    std::string key,
    const InstalledPackage& package,
    std::string author,
    bool playing
);

/// Asks to exchange the installed version with its kept copy.
///
/// @param row the installed row with a kept version
/// @param text the Library's language
/// @return the question with Cancel marked
[[nodiscard]] ui::kit::Question
library_roll_back_question(const ui::library::Installed& row, const ui::library::TextHooks& text);

/// Makes the Library's line for one mission of a campaign.
///
/// @param title the mission's title
/// @param side the side it is played as
/// @param difficulty `easy`, `medium` or `hard`; empty when it names none
/// @return the line
[[nodiscard]] ui::library::MapLine
mission_line(std::string_view title, std::string_view side, std::string_view difficulty);

/// Copies one map pack's name, and one of its maps, onto a Library pack.
///
/// The pack's name, key and game lists are written only while the pack is
/// still empty. A later call adds a map and leaves that head as it was.
/// `with_map` false writes only the head, for a pack whose manifest lists
/// no map.
///
/// @param[in,out] pack the pack
/// @param name the pack's name, used only while the pack is empty
/// @param key the package key, used only while the pack is empty
/// @param supported_games the pack's games, used only while the pack is empty
/// @param required_expansions the pack's expansions, used only while the pack is empty
/// @param title the map's title; empty uses `stem`
/// @param stem the map's file name without its extension
/// @param players how many players the map is for
/// @param size the map's size as written
/// @param description the map's description
/// @param with_map false writes no map line
void append_library_map_pack(
    ui::library::InstalledMaps& pack,
    std::string name,
    std::string key,
    std::vector<std::string> supported_games,
    std::vector<std::string> required_expansions,
    std::string title,
    std::string stem,
    int32_t players,
    std::string size,
    std::string description,
    bool with_map = true
);

/// What removing one installed package did.
struct LibraryRemoval {
    bool removed{}; ///< the folder left the player's folder
    /// Set when the package is in use and nothing was removed.
    std::optional<ui::library::UninstallStep> blocked{};
    /// Set when the folder was not removed, and why.
    std::optional<ui::library::UninstallProblem> problem{};
    /// Folders to delete. The caller deletes them.
    std::vector<std::filesystem::path> discards{};
    std::string detail{}; ///< English, for the log, when nothing was removed
};

/// Removes one installed package, or refuses while it is in use or outside
/// the player's folder for its kind.
///
/// `expected` is what the folder held when the caller decided to remove it.
/// A folder that no longer holds that is not removed. Nothing here asks a
/// question or shows a notice: the caller does.
///
/// @param user_folder the player's folder
/// @param kind the package's kind
/// @param folder the installed folder
/// @param expected what the folder must still hold
/// @param mod_in_use true when this mod is being played
/// @param language_in_use true when this language pack is in use
/// @param timing the waits and hooks of the rename; `expected` is set here
/// @return what it did
[[nodiscard]] LibraryRemoval remove_library_package(
    const std::filesystem::path& user_folder,
    const package_install::PackageKind& kind,
    const std::filesystem::path& folder,
    const package_install::InstalledPackage& expected,
    bool mod_in_use,
    bool language_in_use,
    const package_install::ChangeOptions& timing
);

/// Copies an installed mutator's facts. Names stay empty for the caller to fill.
///
/// @param manifest the installed manifest
/// @return the facts
[[nodiscard]] ui::library::MutatorFacts facts_of(const oa::formats::oamut::Manifest& manifest);

/// Maps a manifest difficulty onto the Library's, in the same order.
///
/// @param difficulty the manifest's difficulty
/// @return the Library's
[[nodiscard]] ui::library::BrainDifficulty
brain_difficulty_of(oa::formats::oabrain::Difficulty difficulty) noexcept;

/// Copies an installed brain's facts. Names stay empty for the caller to fill.
///
/// @param manifest the installed manifest
/// @param network_bytes the networks' files, in bytes, already measured
/// @return the facts
[[nodiscard]] ui::library::BrainFacts
brain_facts_of(const oa::formats::oabrain::Manifest& manifest, uint64_t network_bytes);

/// One command's key change, with where the key editor lists the command.
struct PlacedKeyMove {
    std::size_t area{};          ///< where the command's area comes in the key editor's list
    uint16_t order{};            ///< the command's place within its area
    ui::library::KeyMove move{}; ///< the change the Library's lists show
};

/// Starts one command's key change: where the key editor lists the command,
/// and the command's English name. The keys are the caller's to fill.
///
/// @param action the command
/// @return the change, with no key yet
[[nodiscard]] PlacedKeyMove placed_key_move(const oa::data::input_actions::Action& action);

/// Puts key changes in the key editor's order, by area and then by the
/// command's place in it, and keeps the first most_key_moves.
///
/// @param placed the changes, in any order
/// @return the changes the Library's lists show
[[nodiscard]] std::vector<ui::library::KeyMove> first_key_moves(std::vector<PlacedKeyMove> placed);

/// Which key Primary means on this build, as the Library's lists name it.
///
/// @return the platform
[[nodiscard]] oa::ui::key_bindings::Platform shown_key_platform() noexcept;

/// Returns a chord as the Library's lists show it: its keycaps, and its
/// gesture apart. A key written by its place shows the letter the keyboard
/// prints there.
///
/// @param chord the chord
/// @param map the keyboard the keycaps are read on; the US one when null
/// @return the keycaps and the gesture
[[nodiscard]] ui::library::KeyChord shown_chord(
    const oa::ui::key_bindings::Chord& chord, const oa::ui::key_bindings::KeyboardMap* map = nullptr
);

/// Copies an installed layout's facts: what its manifest says, how many of
/// its commands this build does not know, and the player's own changes on
/// it. The layout is resolved over the game's own key table, as it is when
/// that game plays with it. Names stay empty for the caller to fill.
///
/// @param manifest the installed manifest
/// @param listing the Keys folder, for the own-change count
/// @param game the game's own key table (GameSurface::own_keys); empty for
///        a game whose keys are the engine's defaults, and where no game runs
/// @return the facts
[[nodiscard]] ui::library::KeyLayoutFacts key_facts_of(
    const oa::formats::oakeys::Manifest& manifest,
    const oa::data::key_library::Listing& listing,
    const oa::ui::key_bindings::Layout& game
);

/// Counts the player's own changes on a layout.
///
/// @param listing the Keys folder
/// @param base_id the layout's id, `oa-default` for the engine's own
/// @return how many commands they name; 0 when there are none
[[nodiscard]] uint32_t
own_change_count(const oa::data::key_library::Listing& listing, std::string_view base_id);

/// Forgets a layout that was uninstalled: every preference that names it, the
/// shared one and each mod's, so the next load plays OA default. The
/// player's own changes on it stay in their folder.
///
/// @param[in,out] preferences the stored preferences
/// @param id the layout's id
/// @return true when a preference named it
bool forget_key_layout(oa::platform::preferences::Values& preferences, std::string_view id);

/// How the player's keys are read: their keyboard, the game's own key table,
/// the played mod's letters and the interface.
struct KeyReading {
    /// The keyboard the bindings read keys on.
    oa::ui::key_bindings::KeyboardMap map{oa::ui::key_bindings::KeyboardMap::us()};
    oa::ui::key_bindings::Layout game{}; ///< the game's own key table (GameSurface::own_keys)
    oa::ui::key_bindings::ModData mod{}; ///< the played mod's button keys and letters
    bool left_click{false};              ///< the player uses the left-click interface
    /// What the game does with each action (GameSurface::action_use). An action
    /// it does not have is in no list of moved commands.
    oa::ui::key_bindings::ActionUseHook action_use{};
    void* action_context{}; ///< passed to `action_use`
};

/// Works out what USE would move, from the layout in use to another, with
/// the player's own changes kept on top and without them, as
/// oa::ui::oa_layer::apply_key_use applies them: kept puts the own changes of
/// the layout in use on the new one unless it already has its own, and both
/// keep the new layout's own changes. Nothing is written.
///
/// @param keys_folder the player's Keys folder
/// @param from the layout in use: a package key, or "oa-default"
/// @param to the layout USE names: a package key, or "oa-default"
/// @param reading the player's keyboard, the mod's letters and the interface
/// @return the moves; not known when either layout cannot be read
[[nodiscard]] ui::library::KeyMoves key_moves_between(
    const std::filesystem::path& keys_folder,
    std::string_view from,
    std::string_view to,
    const KeyReading& reading
);

/// Finds the installed mutator whose folder is a package's folder.
///
/// @param listing the Mutators folder
/// @param folder the package's folder
/// @return the mutator, or null
[[nodiscard]] const oa::data::mutator_library::InstalledMutator*
mutator_at(const oa::data::mutator_library::Listing& listing, const std::filesystem::path& folder);

/// Finds the installed brain whose folder is a package's folder.
///
/// @param listing the Brains folder
/// @param folder the package's folder
/// @return the brain, or null
[[nodiscard]] const oa::data::brain_library::InstalledBrain*
brain_at(const oa::data::brain_library::Listing& listing, const std::filesystem::path& folder);

/// Finds the installed layout whose folder is a package's folder.
///
/// @param listing the Keys folder
/// @param folder the package's folder
/// @return the layout, or null
[[nodiscard]] const oa::data::key_library::Installed*
layout_at(const oa::data::key_library::Listing& listing, const std::filesystem::path& folder);

/// Tells whether an installed package is the player's own changes, which
/// are not a Library entry.
///
/// @param package the package
/// @return true for an own- layout
[[nodiscard]] bool own_key_layout(const InstalledPackage& package);

/// Fills the names a player reads on mutator facts: a prerequisite from a
/// mutator of that id, a works-with mod from a mod of that id. `*` and the
/// base game in play (`Inputs::base_game`) stay unnamed. Installed copies
/// are tried before listings.
///
/// @param[in,out] inputs the Library's inputs, listings and installed filled
void name_mutator_facts(ui::library::Inputs& inputs);

/// Fills the names a player reads on a brain's works-with mods. `*` and the
/// base game in play (`Inputs::base_game`) stay unnamed. Installed copies
/// are tried before listings.
///
/// @param[in,out] inputs the Library's inputs, listings and installed filled
void name_brain_facts(ui::library::Inputs& inputs);

/// Fills the names a player reads on a layout's works-with mods. `*` and the
/// base game in play (`Inputs::base_game`) stay unnamed. Installed copies
/// are tried before listings.
///
/// @param[in,out] inputs the Library's inputs, listings and installed filled
void name_key_facts(ui::library::Inputs& inputs);

/// Reads the stored id even after the selected brain has been removed.
/// Use installed_default_brain before assigning a new computer seat.
/// @param values The shared profile.
[[nodiscard]] std::string preferred_brain(const oa::platform::preferences::Values& values);

/// Finds the preferred computer player, or null for built-in or missing.
/// @param values The shared profile.
/// @param installed The current listing of the player's Brains folder.
[[nodiscard]] const data::brain_library::InstalledBrain* installed_default_brain(
    const oa::platform::preferences::Values& values, const data::brain_library::Listing& installed
);

/// Stores the choice or clears it for the built-in player.
/// @param values The shared profile.
/// @param id An installed brain id, empty for built-in.
/// @return Whether the profile needs saving.
[[nodiscard]] bool
choose_default_brain(oa::platform::preferences::Values& values, std::string_view id);

/// Copies the layout preferences and the player's interface scheme into the
/// inputs. The keyboard stays empty, which the picture reads as ANSI. A
/// layout never writes the interface scheme.
///
/// @param[in,out] inputs listings, installed copies and the played mod filled
/// @param preferences the stored preferences
/// @param left_click the player uses the left-click interface
/// @param default_own own changes sitting on OA default
void fill_key_preferences(
    ui::library::Inputs& inputs,
    const std::map<std::string, std::string>& preferences,
    bool left_click,
    uint32_t default_own
);

/// The installed copies behind a Library refresh, for checks of those same rows.
struct CheckPackages {
    oa::data::mutator_library::Listing mutators{};
    oa::data::brain_library::Listing brains{};
};

/// Installs packages waiting in the inbox, then copies installed packages into the Library.
///
/// A mod is resolved for Kingdoms when a Kingdoms row is the one playing, and
/// for Total Annihilation otherwise. A mod whose folder is `played_mod` is
/// marked playing. That folder is remembered for this run of the process and
/// is not written as the Total Annihilation mod folder.
///
/// The game's base id and the mod it plays are copied from `facts` onto the
/// inputs first; a record that names no base game leaves the inputs' own.
/// Each installed mutator, brain and key layout is given its facts, read
/// from its manifest, and the names those facts show. The player's own key
/// changes are not listed.
///
/// @param[in,out] inputs the Library's lists; its games say which title is playing
/// @param user_folder the player's folder
/// @param played_mod the mod folder in use; empty when the game itself is in use
/// @param game_folder the game in play, for shaders that need expansions
/// @param facts what the game in play says of itself: its base id and the mod it plays
/// @param[out] checks receives both listings when the host checks packages, null otherwise
/// @param catalogue_only leave desktop files for the menu's questions
/// @param[in,out] arrived gains the kind of each package installed, null for no list
/// @param arrivals installs the packages that wait, so that one whose files
///     another program holds is taken in by a later call; null waits for it here
/// @return the problems of packages that were not installed; empty when every queued file was
[[nodiscard]] std::string fill_library_packages(
    ui::library::Inputs& inputs,
    const std::filesystem::path& user_folder,
    const std::filesystem::path& played_mod,
    const std::filesystem::path& game_folder,
    const oa::app::LibraryFacts& facts,
    CheckPackages* checks = nullptr,
    bool catalogue_only = false,
    std::vector<const package_install::PackageKind*>* arrived = nullptr,
    PackageArrivals* arrivals = nullptr
);

/// What Play now, Switch off or Uninstall did.
struct LibraryActionResult {
    /// True when the Library should be read again.
    bool reload{false};
    /// Uninstall waits for files another program holds: end_library_removal
    /// says what came of it.
    bool waiting{false};
    /// What Uninstall did. Empty for Play now and Switch off.
    std::optional<LibraryRemoval> removal{};
};

/// Carries out Play now, Switch off or Uninstall for one Library entry.
///
/// Play now remembers the mod's folder in `played_mod`. Switch off clears it.
/// Uninstall removes the package's folder when its step is ask, and returns
/// the removal, including why it removed nothing. Nothing here asks a
/// question or shows a notice: the caller does. Nothing is written as the
/// Total Annihilation mod folder.
///
/// @param user_folder the player's folder
/// @param[in,out] played_mod the mod folder in use
/// @param action the action
/// @param library the Library the entry was read from
/// @param entry the entry
/// @param remembered the preferences that store the Kingdoms mod folder;
///     null stores nothing. Play now writes the folder, and Switch off and
///     uninstall of that folder clear it. Uninstalling a key layout takes
///     away every choice of it (forget_key_layout). The Total Annihilation key is not written.
/// @param removal makes the Uninstall, so that one that must wait does not
///     hold up the caller; null waits for it here
/// @return whether the Library should be read again, and what Uninstall did
[[nodiscard]] LibraryActionResult act_on_library_package(
    const std::filesystem::path& user_folder,
    std::filesystem::path& played_mod,
    ui::library::Action action,
    const ui::library::Library& library,
    const ui::library::EntryId& entry,
    oa::platform::preferences::Values* remembered = nullptr,
    PackageRemoval* removal = nullptr
);

} // namespace oa::app::content
