// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the first draw of a GUI panel a match loads gives it: the face 3.1c
// gives a panel whose GUI file names no picture of its own, the common GUI
// art's BackTile, a nine-frame skin; and the quick keys its buttons' captions
// give them.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/ui/frontend/options.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/gui_layout.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace oa::app {

/// The common GUI art's sequence that faces a panel without a picture of its own.
inline constexpr std::string_view kBackTile = "BackTile";

/// The common GUI art: a panel's face, its lists' frames and its buttons' pictures.
inline constexpr const char* kCommonGuiArt = "anims/commongui.gaf";

/// Places a panel's root as the panel loader's first draw places it on the
/// 640x480 screen with the HUD strip, the records moving with the root.
///
/// A panel that would reach past the screen's right or bottom edge is centred
/// along that side.
///
/// @param[in,out] layout the loaded panel, its records placed on the frame
/// @param placement panel_flag::beside_hud or panel_flag::centre; 0 keeps the
///        position the panel's file gives while the panel fits there
void place_panel(oa::ui::gui_layout::Layout& layout, uint32_t placement);

/// Tiles the BackTile frames over a panel root's rectangle of an RGB image.
///
/// The frames are laid out as `oa::ui::gui_layout::skin_tiles` places them
/// over the root. Frame origins are ignored, and nothing is drawn outside the
/// root.
///
/// @param[in,out] image RGB image the root lies on
/// @param root the panel's root, in the image's pixels
/// @param tile the BackTile sequence
/// @param palette palette the frames' colours index, 4 bytes per colour
void draw_back_tile(
    oa::Image& image,
    const oa::ui::gui_layout::CommonFields& root,
    const oa::formats::gaf::Sequence& tile,
    const oa::PaletteBytes& palette
);

/// Blackens a text field's rectangle on a panel's face, as 3.1c draws a text
/// box, whose words and cursor are drawn over it.
///
/// @param[in,out] image RGB image the field lies on; nothing is drawn outside it
/// @param field the field's record, in the image's pixels
void blacken_field(oa::Image& image, const oa::ui::gui_layout::CommonFields& field);

/// Copies a panel button's letter back onto the loaded gadget.
///
/// The panel model holds the letter the caption gave the button. The gadget
/// record is what the first draw underlines.
///
/// @param button the loaded button
/// @param control the panel record the letter was copied from
void copy_button_letter(
    oa::ui::gui_layout::ButtonFields& button, const oa::ui::frontend::Control& control
);

/// The unit info panel's buttons as the first draw underlines them.
///
/// Each button takes the letter its caption gives it, then the presentation
/// carries that letter.
///
/// @param gadgets the panel's records, root first
/// @return one presentation for each button
[[nodiscard]] std::vector<oa::ui::frontend_renderer::ButtonPresentation>
unit_info_button_presentations(std::vector<oa::ui::gui_layout::Gadget>& gadgets);

} // namespace oa::app
