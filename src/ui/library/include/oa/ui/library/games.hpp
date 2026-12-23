// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The catalogue ids of the Games rows, taken from the game records in
// GameSlot order. One full game and its demo are two rows of one record.
#pragma once

#include "oa/formats/content_needs.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/library/library.hpp"

#include <cstddef>
#include <string>
#include <string_view>

namespace oa::ui::library {

/// The catalogue id of one Games row, in GameSlot order.
///
/// Even rows are a game's id and odd rows its demo, two rows to each record
/// of known_games(), in that table's order.
///
/// @param index the row
/// @return that id; empty when the row is past the records
[[nodiscard]] constexpr std::string_view slot_game_id(std::size_t index) noexcept {
    const auto games = oa::platform::known_games();
    const std::size_t which = index / 2;
    if (which >= games.size() || games[which] == nullptr)
        return {};
    const oa::platform::GameIdentity& game = *games[which];
    return (index % 2) == 0 ? game.id : game.demo_bundle_id;
}

/// The game the Library is showing: the running game without a row, else the
/// playing row, else the stored base, else the first record.
///
/// @param inputs the inputs
/// @return that game's id; a view of the running game's or a stored base's
///     lasts as long as `inputs` does
[[nodiscard]] inline std::string_view library_game_id(const Inputs& inputs) noexcept {
    if (!inputs.games.running.id.empty())
        return inputs.games.running.id;
    for (std::size_t index = 0; index < inputs.games.rows.size(); ++index)
        if (inputs.games.rows[index].playing)
            return slot_game_id(index);
    if (!inputs.content.base_id.empty())
        return inputs.content.base_id;
    const auto games = oa::platform::known_games();
    if (games.empty() || games.front() == nullptr)
        return {};
    return games.front()->id;
}

/// The game the Library is showing.
///
/// @param library the Library
/// @return library_game_id of its inputs
[[nodiscard]] inline std::string_view library_game_id(const Library& library) noexcept {
    return library_game_id(library.inputs);
}

/// Tells whether a game plays the maps of installed map packs.
///
/// Kingdoms' battle rooms do not read them, so its Library offers none.
///
/// @param game a bundle id, a demo id or a profile id
/// @return true for Total Annihilation, and for an id that names no known game
[[nodiscard]] inline bool plays_map_packs(std::string_view game) {
    const std::string players[]{std::string(oa::platform::total_annihilation().id)};
    return oa::formats::content_needs::package_game_refusal(players, game).empty();
}

} // namespace oa::ui::library
