// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pages TA: Kingdoms adds to Settings: Games and Mods.
// The game hands them to the OA layer (GameSurface::registered_pages) and
// carries out what their buttons ask.
#pragma once

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/settings/settings.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::settings {

/// The key the Mods row holds its choice under. It is never stored: OK
/// stores the chosen mod's folder instead.
inline constexpr std::string_view mods_row_key = "kingdoms.mods.row";

/// What a button of the pages asks the game to do.
enum class PageRequest : uint8_t {
    none,       ///< nothing
    library,    ///< open the Library
    play,       ///< ask before starting Total Annihilation
    installed,  ///< show this game's folder
    other,      ///< show Total Annihilation's folder
    mods,       ///< show the Mods folder
    recordings, ///< show the Recordings folder
    change,     ///< choose another folder for this game
    change_ta,  ///< choose Total Annihilation's folder
    atlas,      ///< open the Atlas of Darien
    keys        ///< open the game's own page of its key table
};

/// The pages, with the rows an open Settings dialog reads. They outlive it.
class KingdomsPages {
  public:

    KingdomsPages() = default;
    /// Leaves the rows without an object when they are this one's.
    ~KingdomsPages();
    KingdomsPages(const KingdomsPages&) = delete;
    KingdomsPages& operator=(const KingdomsPages&) = delete;

    /// Makes the pages again for a dialog about to open. The rows of one
    /// object show at a time: those of the last build.
    ///
    /// @param details the installation's facts, whose mods stay valid until the next build
    /// @param request what the game switch can do now, and the profile
    /// @param picker the shell can ask for a folder
    /// @return the pages, valid until the next build
    std::span<const engine_settings::RegisteredPage>
    build(const GameDetails& details, const game_switch::OpenRequest& request, bool picker);

    /// Returns the choice the Mods row opens with: the listed mod whose
    /// folder the profile build() was given holds.
    ///
    /// @return the row's choice; "none" for No Mod
    [[nodiscard]] std::string chosen_mod() const;

    /// Takes what a button asked since the last call.
    ///
    /// @return the request, or none
    PageRequest take_request() { return std::exchange(request_, PageRequest::none); }

  private:

    /// Stores the folder of the mod OK kept, or none for No Mod.
    ///
    /// @param row_choice the Mods row's choice
    void store_mod(std::string_view row_choice) const;

    PageRequest request_{};
    GameDetails details_{}; ///< the facts the rows show
    std::filesystem::path profile_{};
    std::vector<kit::PreferenceRow> games_{};
    std::vector<kit::PreferenceRow> mods_{};
    std::array<engine_settings::RegisteredPage, 2> pages_{};
};

} // namespace oa::ui::settings
