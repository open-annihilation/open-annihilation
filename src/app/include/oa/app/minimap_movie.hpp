// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a replay's playback tells the minimap movie (--minimap-movie and
// --minimap-track, runtime_minimap_movie.cpp): that a frame of the replay
// was played. A headless match the engine steps itself tells it from
// Runtime::step_match_simulation. The header includes no other header of
// the engine's.
#pragma once

namespace oa::app {

class Runtime;

/// Takes the minimap movie's frames that are due by the running match's
/// tick. Network play's playback calls this before and after each frame it
/// plays. It only reads the match, and does nothing when the run asked for
/// no movie and no track.
///
/// @param runtime the running app
void note_minimap_movie_tick(Runtime& runtime);

} // namespace oa::app
