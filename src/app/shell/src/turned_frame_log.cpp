// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/turned_frame_log.hpp"

#include <iostream>
#include <utility>

namespace oa::app {

// Each line is flushed: the run may stop before the next one.
void TurnedFrameLog::starts() {
    if (!std::exchange(started_, true))
        std::cout << "3D view: drawing the first turned frame\n" << std::flush;
}

void TurnedFrameLog::ends() {
    if (!std::exchange(ended_, true))
        std::cout << "3D view: the first turned frame is drawn\n" << std::flush;
}

} // namespace oa::app
