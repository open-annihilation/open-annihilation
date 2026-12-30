// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Enhanced Mode switch of the skirmish setup and the battle room: a
// label "Enhanced Mode" over one of the room's on and off buttons, with the
// OA stamp, reading "Revision 1" or "Off". The two rooms place it, say what
// it shows and who may turn it, and turn it, each in its own way
// (runtime_enhanced_skirmish_button.cpp, runtime_enhanced_room_button.cpp).
#pragma once

#include "room_part_screen.hpp"

#include <cstdint>
#include <string>

namespace oa::app {

/// Where the switch and its label stand, and what they show.
struct EnhancedSwitchPlace : RoomButtonPlace {
    oa::ui::frontend_renderer::SourceRect label_frame{}; ///< the label, in frame pixels
    oa::ui::kit::Rect label{};                           ///< the label, in the layer's points
    uint32_t revision{};                                 ///< the revision played; 0 is Off
    bool on{};                                           ///< the switch is on
    std::string reason{}; ///< who keeps the room Off or lower; empty for none
    std::string lock{};   ///< why a press does not turn it; empty while it does
};

/// The switch as a screen of the OA layer. While it is locked, a press,
/// Return and Space show its card, which says why.
class EnhancedSwitchScreen : public RoomButtonScreen {
  protected:

    /// Makes the switch.
    ///
    /// @param runtime the runtime whose room it stands on
    explicit EnhancedSwitchScreen(Runtime& runtime)
        : RoomButtonScreen(runtime, RoomButtonUse::turns_setting) {}

    /// Puts the switch and its label in the layer's points, and starts the
    /// screen's place with them and the focus margin.
    ///
    /// @param[in,out] laid the place, its frame and label_frame set
    /// @param seen what the layer's screens are placed on
    static void place_parts(EnhancedSwitchPlace& laid, const LayerView& seen);

    /// Places the card while it is open, and finishes the place. The card
    /// gives the revision, the reason, and what a press does or the lock.
    ///
    /// @param[in,out] laid the place, everything else on it set
    /// @param seen what the layer's screens are placed on
    void place_open_card(EnhancedSwitchPlace& laid, const LayerView& seen) const;

    /// Draws the label, the switch with the OA stamp, its value and its
    /// lamp, and the focus marker, in the room's art and fonts.
    ///
    /// @param canvas where it draws
    /// @param laid the place
    /// @param art the room's art
    void draw_switch(
        const oa::ui::kit::Canvas& canvas,
        const EnhancedSwitchPlace& laid,
        const oa::ui::frontend_renderer::RoomArt& art
    ) const;

    /// Returns the switch and its label, for automation, the screen reader
    /// and the pointer.
    ///
    /// The switch is enhanced-mode, which the endpoint lists as
    /// oa.enhanced-mode: a switch named "Enhanced Mode", checked while it is
    /// on, its text "Enhanced Mode · Revision 1" or "Enhanced Mode · off",
    /// its description the reason that keeps the room Off or lower, then the
    /// lock. The label is enhanced-mode.label, an area Tab passes over.
    ///
    /// @param laid the place
    /// @return the display list; empty while the switch does not show
    [[nodiscard]] static oa::ui::kit::DisplayList switch_list(const EnhancedSwitchPlace& laid);

    /// Returns a text that changes when the switch's words, lamp or place do.
    ///
    /// @param laid the place
    /// @return the text
    [[nodiscard]] static std::string switch_seal(const EnhancedSwitchPlace& laid);
};

} // namespace oa::app
