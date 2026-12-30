// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms combat records. The layouts are in combat.h, which compiles as C11
// and as C++20. In C++ the types live in namespace oa::kingdoms.
#pragma once

#include "oa/kingdoms/core/combat.h"

#include <cstddef>
#include <span>

namespace oa::kingdoms {

/// Orientation and pool link passed together to a shot's linked drawing operation.
///
/// @param shot live shot
/// @return the eight bytes starting with roll, in place
[[nodiscard]] inline auto shot_link_part(const KingdomsShot& shot) noexcept {
    const auto bytes = std::span{reinterpret_cast<const std::byte*>(&shot), sizeof(shot)};
    return bytes.subspan<offsetof(KingdomsShot, roll), 8>();
}

/// Resolves the drawing value passed along with the model.
///
/// @param shot live shot
/// @return reference to the firing side's palette member
[[nodiscard]] inline uint32_t shot_shadow_extra(const KingdomsShot& shot) noexcept {
    return shot.palette;
}

/// Reference cleared when the slot is taken and read by the linked draw.
///
/// @param shot live shot
/// @return zero for no link, otherwise the linked object reference
[[nodiscard]] inline oa_ref32 shot_draw_link(const KingdomsShot& shot) noexcept {
    return shot.model;
}

} // namespace oa::kingdoms
