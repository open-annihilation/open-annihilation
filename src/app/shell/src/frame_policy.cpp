// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/frame_policy.hpp"

#include "oa/app/shell/screen_size.hpp"

namespace oa::app {

namespace settings = oa::ui::engine_settings;
namespace display_modes = oa::platform::display_modes;

WindowStart FramePolicy::window_start(
    const FrameStartInputs& inputs,
    const display_modes::DisplayReport& display,
    WindowStartRequest& request
) const {
    request = {};
    request.preferences = inputs.preferences;
    // A stored size the display does not offer shows the desktop's for this
    // run, and a run whose size --resolution names takes no stored size.
    request.screen = shown_screen_size(
        display,
        inputs.start_full_screen ? display_modes::Use::full_screen : display_modes::Use::window,
        inputs.resolution ? settings::desktop_screen_size : inputs.stored
    );
    request.fallback =
        inputs.fallback != settings::desktop_screen_size ? inputs.fallback : traits.menu_canvas;
    request.resolution = inputs.resolution;
    request.command_line = inputs.command_line;
    request.start_full_screen = inputs.start_full_screen;
    return plan_window_start(request);
}

} // namespace oa::app
