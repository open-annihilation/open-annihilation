// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The OA layer (src/ui/oa-layer) by the names the runtime's own screens and
// their checks call it. The runtime makes the layer and fills its two records
// in runtime_game_surface.cpp.
#pragma once

#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/overlays.hpp"
#include "oa/ui/oa_layer/window_placement.hpp"

namespace oa::app {

namespace overlay_placement = oa::ui::oa_layer::overlay_placement;
namespace window_placement = oa::ui::oa_layer::window_placement;

using oa::ui::oa_layer::automation_kind;
using oa::ui::oa_layer::centred_placement;
using oa::ui::oa_layer::clear_drawing;
using oa::ui::oa_layer::frame_to_points;
using oa::ui::oa_layer::FrontButtonAnswer;
using oa::ui::oa_layer::FrontButtons;
using oa::ui::oa_layer::GalleryScreen;
using oa::ui::oa_layer::layer_drawing;
using oa::ui::oa_layer::layer_key;
using oa::ui::oa_layer::layer_paste;
using oa::ui::oa_layer::layer_point;
using oa::ui::oa_layer::LayerAnswer;
using oa::ui::oa_layer::LayerDrawing;
using oa::ui::oa_layer::LayerPlacement;
using oa::ui::oa_layer::LayerScreen;
using oa::ui::oa_layer::LayerView;
using oa::ui::oa_layer::MatchDialogPlace;
using oa::ui::oa_layer::NoticeScreen;
using oa::ui::oa_layer::OaLayer;
using oa::ui::oa_layer::QuestionScreen;
using oa::ui::oa_layer::round_layer_corners;
using oa::ui::oa_layer::window_position;
using oa::ui::oa_layer::WorkScreen;

} // namespace oa::app
