// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle map seen by both order picking and the display.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/core/effect_slot.hpp"

#include <cstddef>

namespace oa::kingdoms::sim::core::tick {

/// The radar has a blip and a highlight sequence for each of five styles.
inline constexpr std::size_t radar_styles = 5;

#pragma pack(push, 1)

/// Pictures and animation references held by the battle map.
struct Radar {
    EffectSlot blink{};
    uint8_t expanded{};
    oa_ref32 mapped_texture{};
    oa_ref32 final_texture{};
    oa_ref32 final_surface{};
    oa_ref32 mapped_surface{};
    oa_ref32 picture_surface{};
    oa_ref32 archive{};
    oa_ref32 blips[radar_styles]{};
    oa_ref32 highlights[radar_styles]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(Radar, 0x8f);
OA_ASSERT_OFFSET(Radar, blink, 0);
OA_ASSERT_OFFSET(Radar, expanded, 0x4e);
OA_ASSERT_OFFSET(Radar, mapped_texture, 0x4f);
OA_ASSERT_OFFSET(Radar, final_texture, 0x53);
OA_ASSERT_OFFSET(Radar, final_surface, 0x57);
OA_ASSERT_OFFSET(Radar, mapped_surface, 0x5b);
OA_ASSERT_OFFSET(Radar, picture_surface, 0x5f);
OA_ASSERT_OFFSET(Radar, archive, 0x63);
OA_ASSERT_OFFSET(Radar, blips, 0x67);
OA_ASSERT_OFFSET(Radar, highlights, 0x7b);

} // namespace oa::kingdoms::sim::core::tick
