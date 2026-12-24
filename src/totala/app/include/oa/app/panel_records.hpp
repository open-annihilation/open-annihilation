// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named controls (ui::hud::PanelControls) of a GUI panel a match loads:
// its records, and the stage and art frame each shows.
#pragma once

#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/hud/boundary.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <string>

namespace oa::app {

/// A loaded panel's records and what its controls show.
struct PanelRecords {
    std::optional<oa::ui::frontend_renderer::ScreenResources>* screen{}; ///< the panel
    std::map<std::string, std::size_t>* stages{}; ///< the stage of a button, by its name
    std::map<std::string, std::size_t>* frames{}; ///< the frame of a picture, by its name
    std::string* typed{}; ///< what its text field holds, as game text; null for none
    void* context{};      ///< passed to `grayed`
    /// Told when a button is greyed out or made live again.
    void (*grayed)(void* context, std::size_t index, bool grayed){};
};

/// Returns the callbacks the panel's code drives its controls through.
///
/// They reach the panel `records` names as each is called, so one that loads
/// another panel in between goes on with the new one.
///
/// @param[in,out] records the panel's records, which outlive the callbacks
/// @return the callbacks
[[nodiscard]] oa::ui::hud::PanelControls panel_record_controls(PanelRecords& records);

} // namespace oa::app
