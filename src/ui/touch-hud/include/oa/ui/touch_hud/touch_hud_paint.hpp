// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Paints the touch and pad controls into a layer. The tones, the font and the
// words are the caller's, so each game keeps its own picture.
#pragma once

#include "oa/platform/text_font.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/paint/painter.hpp"
#include "oa/ui/touch_hud.hpp"

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::touch_hud {

/// The colours a control is painted with. Taken once, when the layer is drawn.
struct Tones {
    oa::ui::paint::Rgba panel{};
    oa::ui::paint::Rgba sheet{};
    oa::ui::paint::Rgba cell{};
    oa::ui::paint::Rgba pressed{};
    oa::ui::paint::Rgba edge{};
    oa::ui::paint::Rgba lit{};
    oa::ui::paint::Rgba lit_pressed{};
    oa::ui::paint::Rgba ink{};
    oa::ui::paint::Rgba label{};
    oa::ui::paint::Rgba quiet{};
    oa::ui::paint::Rgba danger{};
    oa::ui::paint::Rgba danger_panel{};
    oa::ui::paint::Rgba danger_label{};
    oa::ui::paint::Rgba wedge_gap{};
    oa::ui::paint::Rgba on_accent{};
};

/// Picks the controls' colours from a table of the interface kit.
///
/// @param tones the table
/// @return its touch-HUD colours, and the kit's ink on an accent
[[nodiscard]] Tones tones_of(const oa::ui::kit::Tones& tones) noexcept;

/// An RGB picture a build-ring wedge can copy from. Empty when none is open.
struct RgbLayer {
    std::span<const uint8_t> rgb{};
    int width{};
    int height{};
};

/// Where a build-ring wedge's picture comes from and where it is drawn.
struct WedgeArt {
    Rect source{};
    Rect canvas{};
};

/// Interface text into the language the layer is drawn in.
using Translate = std::function<std::string(std::string_view)>;

/// What one draw of the controls needs.
struct PaintContext {
    oa::ui::paint::Painter& painter;
    oa::platform::text_font::FontStack* fonts{};
    float scale_x{1.0F};
    float scale_y{1.0F};
    float point{1.0F};
    const Translate& translate;
    const HudState& state;
    const Frame& frame;
    Tones tones{};
    const RgbLayer* hud_layer{};
    const std::array<WedgeArt, build_ring_slot_count>* pictures{};
    std::optional<std::size_t> mouse_aim{};
};

/// Paints every control the frame lays out.
void paint_controls(const PaintContext& context);

/// Paints the open order ring. Draws nothing when it is closed.
void paint_radial(const PaintContext& context);

} // namespace oa::ui::touch_hud
