// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The online battle room's chat. Its panel gives the chat list no row of its
// own to copy, as the plain battle room's does, so the rows are made here.
#pragma once

#include "menu_controls.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/ui/kit/input.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

/// The lines the online battle room has shown and the line being typed.
class RoomChat {
  public:

    /// The font of the chat list.
    static constexpr std::string_view font = "times new roman (100).gaf";

    std::string typed{}; ///< the unsent line, kept while the panel opens again

    /// Splits a line into rows that fit the list and follows the newest row.
    /// @param[in,out] fonts the fonts the panel draws with
    /// @param face the slot of `font` in `fonts`; a missing font adds nothing
    /// @param line the line as shown, with its writer's name
    void add(PictureCache& fonts, int32_t face, std::string_view line);
    /// Scrolls the list under the pointer by a wheel turn.
    /// @param panel the open room panel
    /// @param event the wheel turn and where the pointer is
    /// @return true when other rows came into view
    bool scroll(const formats::gui::Widget& panel, const MenuEvent& event);
    /// Places the rows in view and the thumb of the list's slider.
    /// @param[in,out] panel the room panel about to be drawn
    /// @return the rows as labels in screen coordinates, empty without a list
    [[nodiscard]] formats::gui::Widget rows(formats::gui::Widget& panel) const;

  private:

    std::vector<std::string> rows_{};
    int32_t hidden_below_{}; ///< rows scrolled out under the list's lower edge
    oa::ui::kit::WheelCarry wheel_{};
};

} // namespace oa::kingdoms::app
