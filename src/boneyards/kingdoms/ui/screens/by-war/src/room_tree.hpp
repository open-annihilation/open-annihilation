// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's chat areas and the gatherings listed in each.
#pragma once

#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_war {

/// Compares two names without regard to ASCII case.
///
/// @param a the first name
/// @param b the second name
/// @return true when `a` comes before `b`
[[nodiscard]] bool name_before(std::string_view a, std::string_view b);

/// One chat area.
struct Area {
    uint32_t id{};
    std::string name{};
};

using Room = kingdoms_ui_screens_by_gatherings::Gathering;

/// One row of the gathering list: an area, or a gathering under it.
struct TreeRow {
    const Area* area{};
    const Room* room{};
};

/// The areas in order of id, and their gatherings in order of name.
class RoomTree {
  public:

    /// Adds an area or renames the one with its id.
    void put(Area area);
    /// Adds a gathering or refreshes the one with its area and id, which stays hidden if it was.
    void put(Room room);
    /// Takes a gathering away. One that is not listed is ignored.
    void remove(uint32_t area, uint32_t room);
    /// Drops the gatherings of every area but one.
    void keep_rooms_of(uint32_t area);

    /// Finds a gathering.
    /// @return the gathering, or null when it is not listed
    [[nodiscard]] Room* find(uint32_t area, uint32_t room);

    /// Chooses the gathering a player enters without naming one: the first by
    /// name with fewer than twenty people, or else the one with the fewest.
    ///
    /// @param area the area to choose in
    /// @return the gathering, or null when the area lists none
    [[nodiscard]] const Room* default_room(uint32_t area) const;

    /// Lists every area, with the gatherings of those that are open under them,
    /// without the hidden ones.
    ///
    /// Outside the Crusades, gatherings whose area has not been listed yet come first.
    ///
    /// @param current the area the player is in
    /// @param opened another area whose gatherings show, 0 for none
    /// @param crusades whether to show gatherings only under listed territories
    /// @return the rows, which hold until the tree changes
    [[nodiscard]] std::vector<TreeRow>
    rows(uint32_t current, uint32_t opened, bool crusades = false) const;

  private:

    std::vector<Area> areas_{};
    std::vector<Room> rooms_{};
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
