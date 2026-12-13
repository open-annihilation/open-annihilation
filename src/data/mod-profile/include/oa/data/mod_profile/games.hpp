// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The base games a mod profile can name. Each game has its own hack registry
// and its own settings key for the overrides of a game played with no mod.
#pragma once

#include "oa/platform/preferences/identity.hpp"

#include <string_view>

namespace oa::data::mod_profile {

/// Total Annihilation, as a profile's requires.base names it. The settings
/// keep the overrides of a game played without a mod under this id. No
/// profile's id can be the same, since an id is kebab-case and this is not.
inline constexpr std::string_view base_game_id = ::oa::platform::total_annihilation().profile_id;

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

/// The base games, Total Annihilation first.
inline constexpr BaseGame base_games[] = {
    {base_game_id,
     ::oa::platform::total_annihilation().profile_name,
     ::oa::platform::total_annihilation().hack_overrides_key},
    {kingdoms_base_game_id,
     ::oa::platform::kingdoms().profile_name,
     ::oa::platform::kingdoms().hack_overrides_key},
};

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

} // namespace oa::data::mod_profile
