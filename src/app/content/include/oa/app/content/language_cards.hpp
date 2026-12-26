// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The cards the first-run setup's language step shows
// (oa/ui/first_run/first_run.hpp), for every game: the languages built into
// the engine, the packs installed, and the packs a registry offers, each
// with its download. The setup before the game and each game's welcome fill
// the step from these.
#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/service.hpp"
#include "oa/data/languages.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/first_run/first_run.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::content {

/// The registry a run with `--check-first-run` reads language packs from,
/// beside the players' own. The check adds it; a played start never reads it.
inline constexpr std::string_view language_check_registry = "ridge";

/// A language pack a registry offers.
struct OfferedLanguage {
    std::string registry{};     ///< the registry's id
    std::string tag{};          ///< the language's tag, which is the pack's key
    std::string own_name{};     ///< the language's name in itself; may be empty
    std::string english_name{}; ///< its English name
    uint64_t bytes{};           ///< the pack's size
    /// What drawing its text needs.
    oa::data::languages::TextNeeds needs{oa::data::languages::TextNeeds::modern_fonts};
};

/// Reads what a catalogue says a pack's text needs.
///
/// @param needs the catalogue's word: game-fonts, modern-fonts or shaping
/// @return the need; the modern fonts for any other word
[[nodiscard]] oa::data::languages::TextNeeds catalogue_needs(std::string_view needs) noexcept;

/// Returns the English name a catalogue gives a language, or the one the
/// engine knows, or the tag. A language written in two ways has the way
/// behind its name whatever the catalogue says, as in "Chinese (Simplified)".
///
/// @param tag the language's tag
/// @param named the catalogue's English name; empty when it names none
/// @return the name
[[nodiscard]] std::string language_english_name(std::string_view tag, std::string_view named);

/// Lists the language packs the catalogues offer, in their order.
///
/// @param catalogues the snapshot
/// @return the packs; one a registry offers without a tag is left out
[[nodiscard]] std::vector<OfferedLanguage> offered_languages(const Snapshot& catalogues);

/// Tells whether the registry the language packs come from can be used.
///
/// An install ID that is off is the only off. A registry the snapshot does
/// not list can be used.
///
/// @param catalogues the snapshot; null before a catalogue is open
/// @param values the preferences, which hold the install ID
/// @param registry the pack's registry, empty for the default registry
/// @return false when its downloads are off
[[nodiscard]] bool language_downloads_on(
    const Snapshot* catalogues,
    const platform::preferences::Values& values,
    std::string_view registry = {}
);

/// Says what the language step tells of the catalogue its packs come from.
///
/// @param catalogues the snapshot; null when no catalogue can be opened
/// @param online downloads are on
/// @param check_registry a check's own registry, which counts too; empty for players
/// @return none once a catalogue was read, reading while one is fetched
[[nodiscard]] ui::first_run::CatalogueNote
language_catalogue_note(const Snapshot* catalogues, bool online, std::string_view check_registry);

/// What the cards are made from.
struct LanguageCardFacts {
    std::string_view shown{};                   ///< the tag of the language in use
    std::span<const OfferedLanguage> offered{}; ///< the packs the registries offer
    std::span<const DownloadView> queue{};      ///< the download queue
    std::string_view check_registry{};          ///< a check's own registry; empty for players
    std::string_view failed_tag{};              ///< a pack that was refused; empty for none
    std::string_view failure{};                 ///< why, already looked up
    bool offline{};                             ///< no pack can be downloaded
};

/// Returns the queue's newest download of a language pack. An earlier one,
/// as a cancelled one the player asked for again, no longer counts.
///
/// @param facts the queue and the registries that count
/// @param tag the language's tag
/// @return the download; null when the queue holds none
[[nodiscard]] const DownloadView*
language_download(const LanguageCardFacts& facts, std::string_view tag);

/// Makes the cards: the built-in languages, the installed packs, then the
/// offered ones that are not installed. One this build cannot draw has no card.
///
/// @param facts what they are made from
/// @return the cards, in order
[[nodiscard]] std::vector<ui::first_run::Card> language_cards(const LanguageCardFacts& facts);

/// Puts new cards in the places the cards on screen have.
///
/// A card that is shown keeps its place beside the ones round it. The others
/// join the ring past the cards the step draws, on the far side from the
/// middle, so none changes under a player about to press it.
///
/// @param shown the cards on screen; none keeps the new cards' own order
/// @param middle the card in the middle, by its index in them
/// @param cards the new cards
/// @return the new cards, in their places
[[nodiscard]] std::vector<ui::first_run::Card> cards_in_place(
    std::span<const ui::first_run::Card> shown,
    int32_t middle,
    std::vector<ui::first_run::Card> cards
);

/// Gives the setup new cards and a new note. The cards it shows keep their
/// places (cards_in_place).
///
/// The card in the middle stays the one the player was on. The first cards,
/// and a list whose shape changed, put it there with no move; without such a
/// card, the language in use is put there.
///
/// @param[in,out] session the setup
/// @param cards the cards
/// @param note what the step tells of the catalogue
/// @param first these are the setup's first cards
/// @return true when what the step shows changed
bool show_language_cards(
    ui::first_run::Session& session,
    std::vector<ui::first_run::Card> cards,
    ui::first_run::CatalogueNote note,
    bool first
);

/// Tells whether two lists of cards show the same thing.
///
/// @param earlier a list
/// @param later a list
/// @return true when they do
[[nodiscard]] bool same_language_cards(
    std::span<const ui::first_run::Card> earlier, std::span<const ui::first_run::Card> later
);

/// Returns the card in the middle of the language step.
///
/// @param session the setup
/// @return the card; null when there is none
[[nodiscard]] const ui::first_run::Card*
centred_language(const ui::first_run::Session& session) noexcept;

/// Returns the language Next on the language step stores, for either game.
///
/// Next on the card the step opened on is no choice once a language is
/// stored: the system's stays the system's, and one this run or this game
/// cannot show is kept. That card is the language in use, or the first card
/// when the step lists none in use. With none stored, Next stores it.
///
/// @param session the setup
/// @param values the preference values
/// @return the card; null when Next stores none, as for a pack that is not
///     installed
[[nodiscard]] const ui::first_run::Card* language_to_store(
    const ui::first_run::Session& session, const platform::preferences::Values& values
);

/// Stops the download of the card in the middle.
///
/// @param[in,out] downloads the queue
/// @param session the setup
/// @param check_registry a check's own registry; empty for players
void cancel_language_download(
    Downloads& downloads, const ui::first_run::Session& session, std::string_view check_registry
);

/// Queues the download of the card in the middle again, when it failed or
/// was cancelled.
///
/// @param[in,out] downloads the queue
/// @param session the setup
/// @param check_registry a check's own registry; empty for players
/// @return false when the queue holds no such download, so the pack is to be
///     queued anew
[[nodiscard]] bool retry_language_download(
    Downloads& downloads, const ui::first_run::Session& session, std::string_view check_registry
);

} // namespace oa::app::content
