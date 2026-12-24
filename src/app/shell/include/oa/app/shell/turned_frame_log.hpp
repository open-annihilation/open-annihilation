// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The run's first turned frame in the log, for both games.
#pragma once

namespace oa::app {

/// Writes a run's first turned frame to the log before and after it is
/// drawn, so that a run that stops while the card draws it says so. A game
/// keeps one for the whole run.
class TurnedFrameLog {
  public:

    /// A turned frame is about to be drawn. Only the first call writes.
    void starts();

    /// A turned frame was drawn whole. Only the first call writes.
    void ends();

  private:

    bool started_{}; ///< the log has the start of the first turned frame
    bool ended_{};   ///< the log has the end of the first turned frame
};

} // namespace oa::app
