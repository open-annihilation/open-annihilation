// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/bink.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::screens_mainmenu {

/// Each movie button keeps its own decoder slots for the lifetime of the menu.
/// Hovering again starts a fresh animation without reopening a file.
class MenuFigures {
  public:

    /// Starts with no buttons.
    MenuFigures();
    /// Closes every button's clips and releases their pictures.
    ~MenuFigures();

    /// Opens the four movie slots of each figure present in the menu.
    ///
    /// @param store the game's files
    /// @param root the menu with its controls and their positions
    void open(const AssetStore& store, const formats::gui::Widget& root);

    /// Restores the idle state while the menu is covered.
    void reset() noexcept;

    /// @return whether another frame is due without a pointer move
    [[nodiscard]] bool active() const noexcept;

    /// Updates the hovered figure, leaving the rest of the menu intact.
    ///
    /// @param[in,out] target the menu before drawing the pointer
    /// @param name the control under the pointer
    /// @param now time in milliseconds, wrapping at the end of the clock
    void draw(present::surface::Frame& target, std::string_view name, uint32_t now);

  private:

    struct Figure;
    std::vector<std::unique_ptr<Figure>> figures_;
    Figure* current_{};
    uint32_t start_{};
    int slot_{};
    // The first move only chooses the figure. Departure waits until a later
    // frame has asked it to appear.
    bool held_{};
};

} // namespace oa::kingdoms::ui::screens_mainmenu
