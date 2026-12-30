// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The world the graphics card draws: the card-ready forms of the game's
// assets, built on the processor once per map. A model's faces can be drawn
// into a frame here when a truecolour picture stands in for a palette frame,
// a feature, an explosion or another sprite animation has a reference draw
// from a truecolour frame whose alpha is its own, and a map's terrain can
// be drawn from a truecolour picture at a higher resolution than its tiles. Pure
// C++20 with no window or platform interface; the engine's presentation
// hands the results to the card.

#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/present/gpu_world/sprite_pages.hpp"
#include "oa/present/gpu_world/sprite_pictures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/gpu_world/terrain_atlas.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
#include "oa/present/gpu_world/texel.hpp"
