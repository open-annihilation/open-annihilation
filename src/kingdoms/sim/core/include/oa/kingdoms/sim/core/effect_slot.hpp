// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One effect countdown. Split out so a sight stamp can name the mark byte
// without taking the rest of the tick records.
#pragma once

#include "oa/base/layout.h"

#include <cstdint>

namespace oa::kingdoms::sim::core::tick {

#pragma pack(push, 1)

/// Radar picture, normal frame, map area and camera footprint, in pixels.
struct RadarPanel {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    int32_t frame_x{};
    int32_t frame_y{};
    int32_t frame_width{};
    int32_t frame_height{};
    int32_t tile_width{};
    int32_t tile_height{};
    int32_t inset_x{};
    int32_t inset_y{};
    int32_t map_width{};
    int32_t map_height{};
    int32_t camera_x{};
    int32_t camera_y{};
    int32_t camera_width{};
    int32_t camera_height{};
};

/// Radar geometry, sight refresh and the blink state advanced on each simulation step.
struct EffectSlot {
    RadarPanel panel{};
    uint8_t mark{};
    int32_t countdown{};
    uint8_t toggle{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(RadarPanel, 0x48);
OA_ASSERT_OFFSET(RadarPanel, x, 0x0);
OA_ASSERT_OFFSET(RadarPanel, y, 0x4);
OA_ASSERT_OFFSET(RadarPanel, width, 0x8);
OA_ASSERT_OFFSET(RadarPanel, height, 0xc);
OA_ASSERT_OFFSET(RadarPanel, frame_x, 0x10);
OA_ASSERT_OFFSET(RadarPanel, frame_y, 0x14);
OA_ASSERT_OFFSET(RadarPanel, frame_width, 0x18);
OA_ASSERT_OFFSET(RadarPanel, frame_height, 0x1c);
OA_ASSERT_OFFSET(RadarPanel, tile_width, 0x20);
OA_ASSERT_OFFSET(RadarPanel, tile_height, 0x24);
OA_ASSERT_OFFSET(RadarPanel, inset_x, 0x28);
OA_ASSERT_OFFSET(RadarPanel, inset_y, 0x2c);
OA_ASSERT_OFFSET(RadarPanel, map_width, 0x30);
OA_ASSERT_OFFSET(RadarPanel, map_height, 0x34);
OA_ASSERT_OFFSET(RadarPanel, camera_x, 0x38);
OA_ASSERT_OFFSET(RadarPanel, camera_y, 0x3c);
OA_ASSERT_OFFSET(RadarPanel, camera_width, 0x40);
OA_ASSERT_OFFSET(RadarPanel, camera_height, 0x44);

OA_ASSERT_SIZE(EffectSlot, 0x4e);
OA_ASSERT_OFFSET(EffectSlot, panel, 0);
OA_ASSERT_OFFSET(EffectSlot, mark, 0x48);
OA_ASSERT_OFFSET(EffectSlot, countdown, 0x49);
OA_ASSERT_OFFSET(EffectSlot, toggle, 0x4d);

} // namespace oa::kingdoms::sim::core::tick
