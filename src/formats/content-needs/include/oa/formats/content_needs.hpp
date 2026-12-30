// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The base games and expansions a package names. One reading, so a mod, a
// map pack, a language pack and a graphics pack agree on which game they
// run with and which expansions must be on.
//
// The reader lives in the formats layer. A graphics pack is a format and
// cannot link the data layer, and the data packages can link a format.
#pragma once

#include "oa/formats/oamod/package_keys.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::formats::content_needs {

/// Keep these ids byte for byte for compatibility with .oa-content records,
/// package manifests, mod profiles and the expansion lists sent to other players.
inline constexpr char developer_units_id[] = "cavedog-units";
inline constexpr char developer_tilesets_id[] = "cavedog-tilesets";

/// One built-in base game or expansion, as this reader knows it.
///
/// The English name and which games an expansion extends are the content
/// table's. An expansion's `extends` slots name those games by their own
/// ids. A base game's slots are empty, and an unused slot is empty.
struct CatalogEntry {
    std::string_view id{};
    std::string_view english_name{};
    bool base_game{false};
    std::string_view extends[2]{};
};

/// The reader's rows, in the content table's order.
///
/// @return every base game and expansion this reader knows
[[nodiscard]] std::span<const CatalogEntry> catalog() noexcept;

/// Reports whether `id` is a base game in `catalog`.
///
/// A demo is a base game. An expansion, a profile id and an unknown id are not.
///
/// @param id a bundle id
/// @return true when that row is a base game
[[nodiscard]] bool known_base_game(std::string_view id) noexcept;

/// Which base games a package runs with when it does not say.
enum class GamesWhenOmitted : uint8_t {
    default_game, ///< mods, map packs and graphics packs: totala
    every_game,   ///< language packs: every base game
};

/// The games and expansions a manifest names, with the defaults filled in.
struct ContentNeeds {
    /// Base games the package runs with, in the order written. When the
    /// manifest omits supportedGames, totala, or every base game for a
    /// language pack. When requires.base names a known base and
    /// supportedGames is omitted, that one game.
    std::vector<std::string> supported_games{};
    /// Expansions that must be on, in the order written. Empty when the
    /// manifest omits requiredExpansions, or writes an empty list.
    std::vector<std::string> required_expansions{};
    /// True when supportedGames was written and the list passed its rules.
    bool games_written{false};
    /// True when requiredExpansions was written and the list passed its rules.
    bool expansions_written{false};
    /// requires.base as written, when it is ta-3.1c, tak-30bb or a base-game
    /// id. Empty when the manifest names no base, or a base this table does
    /// not know. That other text is left to the caller.
    std::string requires_base{};
    /// The bundle id `requires_base` reads as. ta-3.1c is totala and
    /// tak-30bb is kingdoms. Empty when `requires_base` is empty.
    std::string named_base{};
    /// True when requires.base is the string ta-3.1c.
    bool legacy_base{false};
};

/// Reads supportedGames and requiredExpansions, and requires.base as the old form.
///
/// A key that is absent takes its default. A key that breaks a rule appends
/// one problem for each broken item and is left empty; the other key is
/// still read. An id is a built-in base game or expansion. A required
/// expansion must extend at least one supported game, and a refusal names
/// that expansion and the supported games. Each problem names the id. An
/// empty requiredExpansions list means none. An empty supportedGames list
/// is refused, because leaving the key out is the default. requires.base
/// of ta-3.1c reads as totala, tak-30bb reads as kingdoms, and a base-game
/// id reads as itself. With supportedGames omitted, that game is the
/// supported list. When the written supported games are only the other
/// title, the refusal names both. Any other requires.base is left to the
/// caller.
///
/// @param root the manifest's top-level mapping
/// @param requires_block the requires mapping, or null
/// @param when_omitted which games an omitted supportedGames means
/// @param[out] needs the lists that passed, and the defaults
/// @param[in,out] problems one entry appended for each broken rule
void read_content_needs(
    const formats::oamod::Node& root,
    const formats::oamod::Node* requires_block,
    GamesWhenOmitted when_omitted,
    ContentNeeds& needs,
    std::vector<formats::oamod::KeyProblem>& problems
);

/// Reports whether requires.base names a base this table knows.
///
/// ta-3.1c, tak-30bb and a base-game id are known. Anything else is left
/// to the caller of `read_content_needs`.
///
/// @param text the value
/// @return true when it names one
[[nodiscard]] bool known_requires_base(std::string_view text) noexcept;

/// The base games a package runs with when it leaves supportedGames out.
///
/// A manifest and a catalogue entry of one kind ask here, so both mean the
/// same games.
///
/// @param when_omitted what the package's kind means by leaving the key out
/// @param requires_base requires.base as written; empty when there is none
/// @return the one game a known requires.base names, else totala or every
///     base game in the table's order
[[nodiscard]] std::vector<std::string>
games_when_omitted(GamesWhenOmitted when_omitted, std::string_view requires_base);

/// Why a package cannot be used with the game being played.
///
/// Empty when one of the package's games belongs to the same title as
/// `playing_id`, or when `playing_id` is not a base game. The demo and the
/// full game of one title count as the same title here. An empty list
/// means totala, which is what a mod, a map pack or a graphics pack means
/// by leaving supportedGames out. The text names both games.
///
/// @param supported_games the package's supported games, already defaulted
/// @param playing_id the base game being played
/// @return the refusal, or empty when the package can be used
[[nodiscard]] std::string
package_game_refusal(std::span<const std::string> supported_games, std::string_view playing_id);

} // namespace oa::formats::content_needs
