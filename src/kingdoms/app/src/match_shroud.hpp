// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/map/minimap.hpp"

#include <memory>

namespace oa::kingdoms::app {

/// One live shroud picture. Its device outlives the picture.
struct MatchShroud {
    std::unique_ptr<sim::visibility::ShroudPicture> picture{};
    sim::visibility::ShroudDevice device{};

    /// Releases the texture before dropping the picture.
    void close() noexcept;

    /// Drops an earlier picture before making the next one.
    /// @param game match providing the current seat and fog colour
    /// @param owner device and player information for this picture
    /// @quirk Failure to allocate the picture leaves the shroud empty.
    void open(const KingdomsGame& game, const sim::visibility::ShroudDevice& owner);

    /// Releases the shroud picture before its device goes away.
    ~MatchShroud() { close(); }
};

} // namespace oa::kingdoms::app
