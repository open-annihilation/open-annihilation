// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_shroud.hpp"

#include <new>
#include <utility>

namespace oa::kingdoms::app {

void MatchShroud::close() noexcept {
    if (picture) {
        sim::visibility::bind_shroud_texture(*picture, device);
        picture.reset();
    }
}

void MatchShroud::open(const KingdomsGame& game, const sim::visibility::ShroudDevice& owner) {
    close();
    device = owner;
    using sim::visibility::ShroudPicture;
    std::unique_ptr<ShroudPicture> incoming(new (std::nothrow) ShroudPicture{});
    if (incoming) {
        sim::visibility::prepare_shroud(*incoming, game, device);
        picture = std::move(incoming);
    }
}

} // namespace oa::kingdoms::app
