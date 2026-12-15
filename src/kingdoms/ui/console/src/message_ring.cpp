// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/message_ring.hpp"

namespace oa::kingdoms::ui::console {

void clear_message_ring(KingdomsGame& game) noexcept {
    game.ring_write = 0;
    game.ring_read = 0;
}

} // namespace oa::kingdoms::ui::console
