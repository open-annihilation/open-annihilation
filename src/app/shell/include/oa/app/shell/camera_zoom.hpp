// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battlefield zoom's range, its steps and how fast it eases.
#pragma once

namespace oa::app {

/// The zoom floor of Maximum zoom out's Automatic while the processor draws
/// the battlefield (the Off and Basic tiers).
constexpr float kMinBattlefieldZoom = 0.5F;
/// The zoom floor of Maximum zoom out's Automatic while the graphics card
/// draws the battlefield (the Full tier): three times as far out as the
/// processor's floor.
constexpr float kMinFullBattlefieldZoom = kMinBattlefieldZoom / 3.0F;
/// The closest any view zooms in, and Maximum zoom in's closest choice.
constexpr float kMaxBattlefieldZoom = 4.0F;
constexpr float kDefaultBattlefieldZoom = 1.0F;
constexpr float kZoomWheelFactor = 1.15F;
constexpr float kZoomLerpHz = 12.0F;

} // namespace oa::app
