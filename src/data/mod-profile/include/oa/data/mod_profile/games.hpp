// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The base games a mod profile can name. Each game has its own hack registry
// and its own settings key for the overrides of a game played with no mod.
#pragma once

#include "oa/platform/preferences/identity.hpp"

#include <array>
#include <cstddef>
#include <string_view>

namespace oa::data::mod_profile {

/// Total Annihilation, as a profile's requires.base names it. The settings
/// keep the overrides of a game played without a mod under this id. No
/// profile's id can be the same, since an id is kebab-case and this is not.
inline constexpr std::string_view base_game_id = ::oa::platform::first_game().profile_id;

/// Kingdoms, as a profile's requires.base names it. The settings keep that
/// game's no-mod overrides under this id, apart from Total Annihilation's.
inline constexpr std::string_view kingdoms_base_game_id = ::oa::platform::kingdoms().profile_id;

/// One base game a profile can name.
struct BaseGame {
    std::string_view id{};   ///< requires.base, such as "ta-3.1c"
    std::string_view name{}; ///< the name a player reads
    /// The settings key that keeps hack overrides when no mod is selected.
    std::string_view hack_overrides_key{};
};

/// The base games, in the order of known_games().
inline constexpr auto base_games = [] {
    std::array<BaseGame, ::oa::platform::game_count> games{};
    for (std::size_t index = 0; index < games.size(); ++index) {
        const ::oa::platform::GameIdentity& game = *::oa::platform::known_games()[index];
        games[index] = {game.profile_id, game.profile_name, game.hack_overrides_key};
    }
    return games;
}();

/// Finds a base game by the id a profile writes.
///
/// @param id requires.base
/// @return the game, or null when id is not one
[[nodiscard]] inline const BaseGame* find_base_game(std::string_view id) noexcept {
    for (const BaseGame& game : base_games) {
        if (game.id == id)
            return &game;
    }
    return nullptr;
}

/// A value made once for each base game.
///
/// @tparam Value what is kept
template <typename Value>
struct PerBaseGame {
    std::array<Value, base_games.size()> values{};

    /// Makes the value of every base game.
    ///
    /// @param make makes a value from the game's id
    template <typename Make>
    explicit PerBaseGame(const Make& make) {
        for (std::size_t index = 0; index < values.size(); ++index)
            values[index] = make(base_games[index].id);
    }

    /// Returns a game's value.
    ///
    /// @param id the game's id
    /// @return its value; the first game's for an id that is not a base game
    [[nodiscard]] const Value& of(std::string_view id) const noexcept {
        const BaseGame* game = find_base_game(id);
        return values[game != nullptr ? static_cast<std::size_t>(game - base_games.data()) : 0];
    }
};

} // namespace oa::data::mod_profile
