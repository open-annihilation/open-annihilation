// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The numbers of the dialogue that makes a house's crest.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"

#include <cstdint>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {

/// Returns the number a house's crest is sent as, which
/// kingdoms_crusades::crest_from_number takes apart again.
///
/// @param crest a house's crest; its kind is not part of the number
[[nodiscard]] uint32_t pack_crest(const kingdoms_crusades::Crest& crest) noexcept;

/// Returns what one of the dialogue's five shields shows of a part.
///
/// @quirk The shields count down while the slider counts up, so the middle
/// one shows the slider's last value less its value. The crest is sent with
/// the slider's own value.
///
/// @param value the slider's value
/// @param last the slider's last value
/// @param place the shield's place from the middle one, -2 to 2
/// @return the value shown, taken round the slider's range once
[[nodiscard]] int32_t crest_shown(int32_t value, int32_t last, int32_t place) noexcept;

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
