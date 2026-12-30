// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the pages of the Profile list say about the player: the profile the
// server answers with, and the player's standing on each ladder.
#pragma once

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/screens/profile.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_nni {

using kingdoms_ui_screens_by_profile::PageFields;

/// A ladder and its division.
struct Ladder {
    int32_t id{};
    std::optional<int32_t> division{}; ///< none for the first one the player stands on
};

/// Returns the ladder a headline of the Profile list is about.
///
/// @param title the headline
/// @return the ladder; none for a headline about no ladder
[[nodiscard]] std::optional<Ladder> headline_ladder(std::string_view title);

/// The player's profile and standings, as the server last gave them.
class Standings {
  public:

    /// Takes the player's profile.
    /// @param reply the answer's fields
    void take_profile(const screens::ProfileFields& reply);

    /// Takes the player's standing on a ladder, in place of an earlier one.
    /// @param id the ladder
    /// @param division its division
    /// @param reply the answer's fields
    void take_ladder(int32_t id, int32_t division, const screens::ProfileFields& reply);

    /// Tells whether the profile names a side in the Crusades.
    [[nodiscard]] bool in_crusades() const;

    /// Returns the fields the page of a headline shows.
    ///
    /// A headline's ladder gives its standing, over which the profile's own
    /// fields stand. Without that standing "Your Profile" has the profile's
    /// fields and any other headline none, so its page shows its own words.
    ///
    /// @param title the headline
    [[nodiscard]] PageFields of(std::string_view title) const;

  private:

    struct Standing {
        int32_t id{}, division{};
        PageFields fields{};
    };

    PageFields profile_{};
    std::vector<Standing> standings_{}; ///< in the order they came
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_nni
