// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a battle room seats computer players, alone and over a network.
#pragma once

#include "oa/kingdoms/core/game.h"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::formats::gui {
struct Widget;
}

namespace oa::kingdoms::data::languages {
struct TranslationTable;
}

namespace oa::kingdoms::ui::screens_skirmish {

/// The computer players' names, shuffled once, and the words of the menus.
class ComputerNames {
  public:

    /// Starts without names or words.
    ComputerNames();
    /// Releases the names and words.
    ~ComputerNames();

    /// Reads the installed names and the menus' words, and shuffles the names.
    /// @param assets mounted game files
    /// @param[in,out] seed random stream of the shuffle
    void load(const AssetStore& assets, uint32_t& seed);

    /// Reads the installed names and shuffles them, with words already loaded.
    ///
    /// The object keeps no words of its own, so label() returns the key.
    /// @param assets mounted game files
    /// @param[in,out] seed random stream of the shuffle
    /// @param words the menus' words, used only during the call
    void
    load(const AssetStore& assets, uint32_t& seed, const data::languages::TranslationTable& words);

    /// Takes the next name, starting over after the last.
    /// @return the name, valid as long as this object, or null without installed names
    [[nodiscard]] const char* next();

    /// Translates one of the menus' words.
    /// @param key the word as the panel names it
    /// @return the word in the player's language, or the key itself when it has none
    [[nodiscard]] const char* label(const char* key) const;

  private:

    struct Lists;
    std::unique_ptr<Lists> lists_;
};

/// Names a computer player from a profile's format, cut to 16 characters.
/// @param format text with one %s, for the player's name, and at most one %d, for the seat
/// @param player name of the player at this machine
/// @param seat the computer player's seat
/// @return the name
[[nodiscard]] std::string
formatted_computer_name(std::string_view format, const char* player, uint8_t seat);

/// What a click on the name in a battle room's row asks for.
enum class NameClick : uint8_t {
    none,  ///< the row belongs to a player
    seat,  ///< the row is empty: seat the next computer player
    clear, ///< the row holds a computer player of this machine: remove it
};

/// Reads a click on a row's name.
/// @param seat the row's seat
/// @return what the click asks for
[[nodiscard]] NameClick click_name(const KingdomsPlayer& seat) noexcept;

/// Selects the next free colour, including wrap from an empty seat.
/// @param game the battle's seats
/// @param info the players' settings, by one-based reference
/// @param slot the seat whose colour the search starts at; without a colour it starts at the first
/// @return the first colour no seated player has, or that seat's own when every one is taken
[[nodiscard]] uint8_t
next_colour(const KingdomsGame& game, std::span<const KingdomsPlayerInfo> info, size_t slot);

/// Words a side's name as a battle room's row shows it, `ARAMON` as `Aramon`.
/// @param name the side's name in the installed table
/// @return the name with every letter after its first in lower case, or a language pack's
///         wording of it
[[nodiscard]] std::string side_caption(std::string_view name);

} // namespace oa::kingdoms::ui::screens_skirmish
