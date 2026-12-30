// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "menu_controls.hpp"
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/ui/toolkit/services.hpp"

#include <memory>

namespace oa::kingdoms::app {

/// Holds the live images of both unit cards for the lifetime of a battle.
class GaugeImages {
  public:

    /// Connects the image table to the battle's decoded pictures.
    /// @param store mounted game files
    /// @param[in,out] cache shared panel pictures
    GaugeImages(AssetStore& store, PictureCache& cache);

    /// Releases the table after its animated controls have been destroyed.
    ~GaugeImages();

    /// Binds the picture operations without changing the widget host.
    /// Install images in the toolkit while constructing, ticking or drawing a card.
    /// @param[in,out] hooks control operations
    void bind(oa::kingdoms::ui::gui::AnimHooks& hooks);

    oa::ui::toolkit::ImageService images{};
    present::surface::Frame* target{};
    KingdomsUi ui{};

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::app
