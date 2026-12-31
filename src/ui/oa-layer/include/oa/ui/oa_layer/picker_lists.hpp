// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lists the mutator picker and the brain picker show, built once for
// every game: the installed mutators and the catalogues' with the download
// queue, and the installed brains after the built-in player. A game's feed
// (oa/app/shell/picker_feeds.hpp) fills a sources record with what it plays
// and where its packages are, and calls the builder. The builders read no
// game and no window. A manifest's words are resolved for the language the
// interface shows, and an icon is decoded, only here.
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/service.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/mutator_picker/model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::oa_layer {

/// Returns the hooks the pickers and their lists look words up through:
/// the interface's words in the language shown.
///
/// @return the hooks
[[nodiscard]] oa::ui::library::TextHooks picker_text_hooks();

/// What the mutator picker and the list builder share while the picker is
/// open: the catalogue the list was built from, the rows' pictures, the
/// downloads the picker queued and the set its next list is about. The
/// engine keeps one (EngineServices::mutator_list_hold); the picker empties
/// it as it closes.
struct MutatorListHold {
    /// The catalogue the builder last built, which a switch-on asks for the
    /// packages to queue. Empty while a feed that builds none is installed.
    std::optional<oa::ui::library::Library> library{};
    /// Badge pictures. Pointers into this stay valid until it is cleared.
    std::deque<oa::ui::library::Badge> badges{};
    /// Which badge a mutator id already has, so an icon is not read twice.
    std::map<std::string, std::size_t> badge_index{};
    /// Icons that failed to decode this opening, so they are not read again.
    std::set<std::string> badge_failed{};

    /// One download the picker queued.
    struct Tracked {
        std::string id{};       ///< the mutator's id
        std::string registry{}; ///< the registry it was queued from
        std::string key{};      ///< the package key
        uint64_t queue_id{};    ///< the queue's item
        /// The row shows it as waiting until a list brings the download.
        bool synthetic{false};
        /// Where the download stood when it was last read.
        oa::ui::library::QueueItem::Phase phase{oa::ui::library::QueueItem::Phase::waiting};
    };

    std::vector<Tracked> tracked{}; ///< the downloads the picker queued
    /// Why a mutator was refused, shown until a real download or an install
    /// replaces it.
    std::map<std::string, std::string> notes{};
    /// The On set the next list and the next check are about. The picker
    /// writes it before it asks for a list or for a check.
    std::vector<oa::ui::mutator_picker::Chosen> shown_on{};
};

/// The pictures the brain picker's rows point at, kept until the picker
/// closes. A deque, so a new picture does not move one a row already points
/// at.
struct BrainListHold {
    std::deque<oa::ui::library::Badge> badges{}; ///< the rows' pictures
};

/// The engine's readers the builders call for a package's pictures and a
/// catalogue mutator's facts. They are the same for every game. A null
/// reader leaves what it would read as it is made: no picture, empty facts.
struct PackageReaders {
    void* context{}; ///< passed back to the three picture readers

    /// Decodes an installed package's icon. Nothing for a file that is
    /// missing, too large or not a picture.
    std::optional<oa::ui::library::Badge> (*icon)(
        void* context, const std::filesystem::path& file
    ){};

    /// Asks for a catalogue entry's picture, which arrives in a later list.
    void (*ask_picture)(void* context, std::string_view registry, std::string_view url){};

    /// Returns a catalogue entry's picture once it has arrived.
    std::optional<oa::ui::library::Badge> (*cached_picture)(
        void* context, std::string_view registry, std::string_view url
    ){};

    /// Copies a catalogue mutator's facts from its entry.
    oa::ui::library::MutatorFacts (*listed_mutator)(const oa::data::catalogue::Package& package){};
};

/// Where the mutator list is read from.
struct MutatorListSources {
    std::filesystem::path folder{}; ///< the player's Mutators folder
    /// The mod being played. An empty id is the base game.
    oa::ui::library::PlayedMod played{};
    /// The id packages name the base game by, as LibraryFacts::base_game.
    std::string_view base_game{};
    /// The base game's name, in English, shown for a mutator that names it.
    std::string_view base_name{};
    /// The catalogues. Null lists the installed folder and no catalogue row.
    const oa::app::content::Snapshot* snapshot{};
    /// The game being played, as `supportedGames` names it. A mutator listed
    /// for other games only is left out. Empty leaves none out.
    std::string_view game{};
    /// The catalogues an installed mutator's games are read from when its own
    /// record names none. Null reads `snapshot`.
    const oa::app::content::Snapshot* games{};
    /// The download queue, as its view was copied. Null is an empty queue.
    const std::vector<oa::app::content::DownloadView>* downloads{};
    PackageReaders readers{}; ///< the engine's readers
};

/// One built mutator list, and the installed folder it was built from.
struct MutatorListBuilt {
    oa::ui::mutator_picker::Inputs inputs{};        ///< the mutators and how words are looked up
    oa::data::mutator_library::Listing installed{}; ///< the one listing of the folder
};

/// Builds the mutators the picker can show: every installed mutator, but one
/// that its record or its catalogue lists for other games only, then
/// every catalogue entry not installed, each with its options, its
/// prerequisites, why it cannot be switched on, its download and its
/// picture. The picker fills the setup, the set, the mod's name and the
/// clash default; the feed fills the verdicts.
///
/// The folder is listed once. The hold's catalogue is rebuilt, the phase of
/// each download it tracks is read from the queue, and a picture is kept in
/// it the first time it is decoded.
///
/// @param[in,out] hold what the picker and the builder share
/// @param sources where the list is read from
/// @return the mutators, and the folder's listing
[[nodiscard]] MutatorListBuilt
build_mutator_inputs(MutatorListHold& hold, const MutatorListSources& sources);

/// Returns resolved mutators as the set the mutator picker opens on: each
/// one's id, its options as a manifest writes them and its clash mode.
///
/// @param resolved the mutators, in play order
/// @return the set, in the same order
[[nodiscard]] std::vector<oa::ui::mutator_picker::Chosen>
chosen_from_resolved(std::span<const oa::data::mutators::ResolvedMutator> resolved);

/// Finds the packages of a set USE THESE handed, with their typed options
/// and the clash modes chosen.
///
/// @param set the set, in play order
/// @param listing the player's Mutators folder, listed once for the whole set
/// @param[out] error what is wrong, when a mutator cannot be used
/// @return the mutators, in the same order; nothing when one cannot be used
[[nodiscard]] std::optional<std::vector<oa::data::mutators::ResolvedMutator>> resolve_chosen(
    std::span<const oa::ui::mutator_picker::Chosen> set,
    const oa::data::mutator_library::Listing& listing,
    std::string& error
);

/// Resolves a check in prerequisite order, ending with the package to check.
/// Off packages use defaults for the whole list.
///
/// @param listing the installed mutators
/// @param id the package to check
/// @param on the choices in the picker, empty in the Library
/// @param digests cached folder digests, null to read afresh
/// @param changed a new choice for the checked package, null to use the shown one
/// @return the list, empty on a cycle or a package that cannot be resolved
[[nodiscard]] std::optional<std::vector<oa::data::mutators::ResolvedMutator>> resolve_shown_list(
    const oa::data::mutator_library::Listing& listing,
    std::string_view id,
    std::span<const oa::ui::mutator_picker::Chosen> on,
    oa::data::mutators::FolderDigests* digests,
    const oa::ui::mutator_picker::Chosen* changed = nullptr
);

/// Tests whether the checked package itself declares map changes.
/// @param list the check in prerequisite order
/// @return true for a maps layer on the last package
[[nodiscard]] bool list_declares_maps(std::span<const oa::data::mutators::ResolvedMutator> list);

/// One mod the game lists, by which a brain's works-with entry is named.
struct ListedMod {
    std::string id{};   ///< the mod's manifest id
    std::string name{}; ///< the name a player reads; empty names nothing
};

/// Where the brain list is read from.
struct BrainListSources {
    /// The game the seat plays. Empty keeps the Library's default.
    std::string_view base_game{};
    /// The installed brains, already listed. Null lists the built-in player
    /// alone.
    const oa::data::brain_library::Listing* installed{};
    /// The income a brain's level plays at in this game, for a level its
    /// manifest writes as easy, medium and hard, in that order. The default
    /// gives each its own.
    std::array<oa::data::brain_library::Difficulty, 3> level_incomes{
        oa::data::brain_library::Difficulty::easy,
        oa::data::brain_library::Difficulty::medium,
        oa::data::brain_library::Difficulty::hard
    };
    /// The mod being played. An empty id is the base game.
    oa::ui::library::PlayedMod played{};
    std::vector<std::string> expansions{}; ///< the expansions that are on
    std::vector<ListedMod> mods{};         ///< the mods the game lists, in its order
    PackageReaders readers{};              ///< the engine's readers
};

/// Lists the brains the picker can show: the built-in player first, then
/// the installed brains by name, each with its levels, its options, the mods
/// it works with and why it cannot play, as this build, the mod played and
/// the expansions decide.
///
/// The hold's pictures are dropped first and each icon is decoded again. No
/// folder is listed and no script is run.
///
/// @param[in,out] hold the rows' pictures
/// @param sources where the list is read from
/// @return the brains, in the order the picker lists them
[[nodiscard]] std::vector<oa::ui::brain_picker::Brain>
list_picker_brains(BrainListHold& hold, const BrainListSources& sources);

} // namespace oa::ui::oa_layer
