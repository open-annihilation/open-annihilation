// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms combat records. The layouts are in combat.h, which compiles as C11
// and as C++20. In C++ the types live in namespace oa::kingdoms.
#pragma once

#include "oa/kingdoms/core/combat.h"

#include <cstddef>
#include <cstring>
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

/// Extra drawing value stored after the twelve shadow sprite bytes.
///
/// @param shot live shot
/// @return the last word of the shadow state
[[nodiscard]] inline uint32_t shot_shadow_extra(const KingdomsShot& shot) noexcept {
    uint32_t value;
    std::memcpy(
        &value, std::span{shot.weapon_shadow_state}.last<sizeof(value)>().data(), sizeof(value)
    );
    return value;
}

/// Reference cleared when the slot is taken and read by the linked draw.
///
/// @param shot live shot
/// @return zero for no link, otherwise the linked object reference
[[nodiscard]] inline oa_ref32 shot_draw_link(const KingdomsShot& shot) noexcept {
    oa_ref32 link;
    std::memcpy(&link, shot.cleared, sizeof(link));
    return link;
}

} // namespace oa::kingdoms
