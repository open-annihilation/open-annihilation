// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The run's first turned frame in the log: a line before it is drawn, already
// written should the drawing never return, one after it, and none for the
// frames that follow.

#include "oa/app/shell/turned_frame_log.hpp"

#include "oa/test/check.hpp"

#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::ostringstream log;
    std::streambuf* const console = std::cout.rdbuf(log.rdbuf());
    oa::app::TurnedFrameLog frames;
    frames.starts();
    const std::string before = log.str();
    // A frame that failed is drawn again, and is still the first.
    frames.starts();
    frames.ends();
    frames.starts();
    frames.ends();
    const std::string after = log.str();
    std::cout.rdbuf(console);
    OA_CHECK(before == "3D view: drawing the first turned frame\n");
    OA_CHECK(after == before + "3D view: the first turned frame is drawn\n");
    return oa::test::check_exit_status();
}
