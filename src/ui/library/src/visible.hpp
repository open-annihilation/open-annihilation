// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the model and layout match maps, and how the catalogue filters,
// ranks and orders the visible list.
#pragma once

#include "oa/formats/content_needs.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/library.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::library {

/// Returns the installed pack an entry is, by its key and registry, or by
/// its name when the pack names no key.
///
/// @param library the model
/// @param entry the entry
/// @return the pack; null when the entry is not an installed map pack
[[nodiscard]] inline const InstalledMaps*
installed_pack(const Library& library, const Entry& entry) {
    if (entry.id.kind != Kind::map_pack)
        return nullptr;
    const InstalledMaps* by_name = nullptr;
    for (const InstalledMaps& pack : library.inputs.map_packs) {
        if (!pack.key.empty() && pack.key == entry.id.key && pack.registry == entry.id.registry)
            return &pack;
        if (pack.key.empty() && pack.name == entry_name(entry))
            by_name = &pack;
    }
    return by_name;
}

/// Returns the installed map that is the same as a listed one: the stem
/// when both name one, else the title.
///
/// @param pack the installed pack
/// @param listed the catalogue's map
/// @return the installed map; null when none matches
[[nodiscard]] inline const MapLine*
installed_map(const InstalledMaps& pack, const MapLine& listed) {
    if (!listed.stem.empty()) {
        for (const MapLine& map : pack.maps)
            if (map.stem == listed.stem)
                return &map;
    }
    for (const MapLine& map : pack.maps)
        if ((listed.stem.empty() || map.stem.empty()) && map.name == listed.name)
            return &map;
    return nullptr;
}

/// Folds ASCII letters to lower case; other bytes stay as they are.
///
/// @param text the text
/// @return the folded text
[[nodiscard]] std::string folded(std::string_view text);

/// Cuts a search to max_query_bytes at a character boundary.
///
/// @param query the search
/// @return the search, whole when it fits
[[nodiscard]] std::string_view capped_query(std::string_view query);

/// Tells, for each entry, whether a filter keeps it on the tab shown,
/// before the tag and the search.
///
/// @param library the Library
/// @param filter the filter
/// @return one flag per entry, in the entries' order
[[nodiscard]] std::vector<bool> kept_by_filter(const Library& library, Filter filter);

/// Tells whether an entry has the tag shown.
///
/// @param library the Library
/// @param entry one of its entries
/// @return true when its listing has the tag, and for every entry while no tag is shown
[[nodiscard]] bool has_shown_tag(const Library& library, const Entry& entry);

/// Recomputes the visible entries and their order from the tab, its filter, the tag and the search.
///
/// A tag the tab does not offer under its filter hides nothing, and is not cleared.
///
/// @param[in,out] library the Library; only `visible` changes
void update_visible(Library& library);

/// Tells whether a package's games fit the game the Library is showing.
///
/// A language pack, a mutator, a brain or a key layout that names no game
/// fits every game. Every other empty list means Total Annihilation. A
/// package for another title is omitted, so the lists follow the game
/// being played.
///
/// @param games the package's games
/// @param playing the game being shown
/// @param kind the package's kind
/// @return true when the package stays on the lists
[[nodiscard]] inline bool
games_fit(std::span<const std::string> games, std::string_view playing, Kind kind) {
    if (games.empty() && (kind == Kind::language || kind == Kind::mutator || kind == Kind::brain ||
                          kind == Kind::key_layout))
        return true;
    // The catalogue's check refuses nothing for a game it does not know, which
    // takes the packages that name it.
    if (!playing.empty() && !oa::formats::content_needs::known_base_game(playing))
        return std::find(games.begin(), games.end(), playing) != games.end();
    return oa::formats::content_needs::package_game_refusal(games, playing).empty();
}

/// The games an entry names. An installed list that names any wins, then a listing's.
///
/// @param entry the entry
/// @return that list; empty when neither names one
[[nodiscard]] inline const std::vector<std::string>& package_games(const Entry& entry) {
    static const std::vector<std::string> none;
    if (entry.installed != nullptr && !entry.installed->supported_games.empty())
        return entry.installed->supported_games;
    if (entry.listing != nullptr && !entry.listing->supported_games.empty())
        return entry.listing->supported_games;
    if (entry.installed != nullptr)
        return entry.installed->supported_games;
    if (entry.listing != nullptr)
        return entry.listing->supported_games;
    return none;
}

/// Tells whether an entry stays while `playing` is the game being shown.
///
/// The base game, a built-in language, the built-in computer player and OA
/// default stay for every game.
///
/// @param entry the entry
/// @param playing the game being shown
/// @return true when it stays
[[nodiscard]] inline bool entry_fits(const Entry& entry, std::string_view playing) {
    if (is_base_game(entry.id) || is_built_in_language(entry.id) || is_built_in_brain(entry.id) ||
        is_built_in_layout(entry.id))
        return true;
    return games_fit(package_games(entry), playing, entry.id.kind);
}

/// Tells whether an installed package stays while `playing` is the game being shown.
///
/// @param item the package
/// @param playing the game being shown
/// @return true when it stays
[[nodiscard]] inline bool installed_fits(const Installed& item, std::string_view playing) {
    if (is_base_game(EntryId{item.registry, item.kind, item.key}) ||
        is_built_in_language(EntryId{item.registry, item.kind, item.key}) ||
        is_built_in_brain(EntryId{item.registry, item.kind, item.key}) ||
        is_built_in_layout(EntryId{item.registry, item.kind, item.key}))
        return true;
    return games_fit(item.supported_games, playing, item.kind);
}

/// Tells whether a map pack stays while `playing` is the game being shown.
///
/// @param pack the pack
/// @param playing the game being shown
/// @return true when it stays
[[nodiscard]] inline bool map_pack_fits(const InstalledMaps& pack, std::string_view playing) {
    return games_fit(pack.supported_games, playing, Kind::map_pack);
}

/// Tells whether a tab holds entries of a kind.
///
/// @param tab the tab
/// @param kind the kind
/// @return true for its own kind on Mods, Maps, Mutators, Brains and
///     Languages, every kind on Updates, and none on Active or Registries
[[nodiscard]] inline bool tab_holds(Tab tab, Kind kind) {
    switch (tab) {
    case Tab::games:
    case Tab::active:
    case Tab::replays:
        return false;
    case Tab::mods:
        return kind == Kind::mod;
    case Tab::maps:
        return kind == Kind::map_pack;
    case Tab::mutators:
        return kind == Kind::mutator;
    case Tab::brains:
        return kind == Kind::brain;
    case Tab::keys:
        return kind == Kind::key_layout;
    case Tab::languages:
        return kind == Kind::language;
    case Tab::graphics:
        return kind == Kind::graphics_pack;
    case Tab::updates:
        return true;
    case Tab::registries:
        return false;
    }
    return false;
}

} // namespace oa::ui::library
