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

/// The title of one Games row.
///
/// @param slot the row
/// @return the game's name, or its demo's title
[[nodiscard]] constexpr std::string_view slot_title(GameSlot slot) noexcept {
    const oa::platform::GameIdentity& game = oa::platform::game_identity(game_of(slot));
    return is_demo(slot) ? game.demo_title : game.name;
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

} // namespace oa::ui::library
