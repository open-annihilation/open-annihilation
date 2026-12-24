// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The error a video capture ends the game with (video_capture.hpp). It names
// no SDL type, so a start built without the platform layer can pass it on.
#pragma once

#include <stdexcept>

namespace oa::app {

/// A video capture that cannot start or go on. It ends the program with its
/// own words, whichever game was being captured.
class CaptureError : public std::runtime_error {
  public:

    using std::runtime_error::runtime_error;
};

} // namespace oa::app
