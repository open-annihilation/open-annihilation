// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Playfield helpers that stay with the battle display.
#pragma once

#include "oa/kingdoms/core/ui.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

/// The radar has a blip and a highlight sequence for each of five styles.
inline constexpr std::size_t radar_styles = 5;

#pragma pack(push, 1)

/// Pictures and animation references held by the battle map.
struct Radar {
    uint8_t view_and_blink[0x4f]{};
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
OA_ASSERT_OFFSET(Radar, view_and_blink, 0);
OA_ASSERT_OFFSET(Radar, mapped_texture, 0x4f);
OA_ASSERT_OFFSET(Radar, final_texture, 0x53);
OA_ASSERT_OFFSET(Radar, final_surface, 0x57);
OA_ASSERT_OFFSET(Radar, mapped_surface, 0x5b);
OA_ASSERT_OFFSET(Radar, picture_surface, 0x5f);
OA_ASSERT_OFFSET(Radar, archive, 0x63);
OA_ASSERT_OFFSET(Radar, blips, 0x67);
OA_ASSERT_OFFSET(Radar, highlights, 0x7b);

/// Picture operations supplied by the radar display.
struct RadarHooks {
    void* context{};
    /// Releases the receiver's two textures and its picture, mapped and final
    /// surfaces, clearing the three surface references. Null is fatal.
    void (*release_pictures)(void* context, Radar& radar){};
};

/// Releases the radar pictures, clears both sets of animation references
/// and frees the blip archive when one is loaded.
///
/// @param[in,out] radar battle map whose pictures and animations are retired
/// @param[in,out] archives owned byte buffers indexed by the radar's archive slot, zero for none
/// @param hooks required picture release operation
void ui_hud_release_radar(
    Radar& radar, std::span<std::unique_ptr<uint8_t[]>> archives, const RadarHooks& hooks
);

/// Names this part of the battle display still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_playfield() noexcept;

} // namespace oa::kingdoms::ui::hud
