// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the Library reads from the game it is shown over. A game fills one
// record through its surface (oa/app/shell/game_surface.hpp), and the code
// that fills the Library's inputs reads it. The record is here, beside the
// Library's inputs, so that code needs no game surface to name it.
#pragma once

#include "oa/data/replays/replays.hpp"
#include "oa/ui/library/library.hpp"

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::app {

/// What the Library reads from the game. Orders are the settings in effect,
/// so this has no field for which pointer button gives them.
struct LibraryFacts {
    /// The id packages name the base game by. Total Annihilation is
    /// "ta-3.1c". The view must outlive the call that fills this.
    std::string_view base_game{};
    /// The game's name as the player sees it, from a game that has no row on
    /// Games (oa::ui::library::GameSlot). Games then shows it above the rows,
    /// with `base_game` as its id. Empty for a game that has a row.
    std::string_view unlisted_name{};
    oa::ui::library::PlayedMod played{}; ///< the mod being played
    /// The mod being played when no installed package is marked playing.
    std::optional<oa::ui::library::PlayingMod> playing_mod{};
    bool mod_from_command_line{}; ///< the command line chose this run's mod
    /// The base game entry's badge. Empty shows the entry's letters.
    std::optional<oa::ui::library::Badge> base_game_badge{};
    oa::ui::library::ContentSnapshot content{}; ///< the base game and its expansions
    std::filesystem::path recordings{};         ///< the folder its replays are in
    /// The kinds extensions register, in the order they did.
    std::vector<oa::data::replays::Kind> replay_kinds{};
    /// Lists and reads the game's own recordings. Without a `fill`, its
    /// replays are `.oademo` and `.tad` files.
    oa::data::replays::ReplayReader replay_reader{};
};

} // namespace oa::app
