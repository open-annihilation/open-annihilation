// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"

namespace oa::kingdoms::ui::console {

/// Resets both message cursors at match start without overwriting any messages.
/// @param[in,out] game match that owns the message ring
void clear_message_ring(KingdomsGame& game) noexcept;

} // namespace oa::kingdoms::ui::console
