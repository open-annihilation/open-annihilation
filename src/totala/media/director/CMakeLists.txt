# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The director's camera: views on a map, the engine camera that draws one,
# a script's shots compiled to frames, transitions and the frame clock.
oa_add_module_library(oa-media-director src/director.cpp src/director_clock.cpp
  src/director_transition.cpp
  PUBLIC oa-formats-oascript
  PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(media-director tests/director_test.cpp
    PRIVATE oa-platform-shims oa-media-director oa-base-sha256 oa-options)
  oa_add_module_test(media-director-clock tests/director_clock_test.cpp
    PRIVATE oa-media-director oa-options)
  oa_add_module_test(media-director-transition tests/director_transition_test.cpp
    PRIVATE oa-media-director oa-options)
endif()

# The director's planner: a replayed game's timeline, its recorder and the
# shots planned from it.
oa_add_module_library(oa-media-director-planner src/timeline_recorder.cpp src/planner.cpp
  src/planner_analysis.cpp src/planner_framing.cpp src/planner_subjects.cpp
  PUBLIC oa-media-director oa-formats-oascript oa-sim-match-runtime oa-core-types
  PRIVATE oa-sim-simulation-state oa-options)
if(BUILD_TESTING)
  oa_add_module_test(media-director-planner-recorder tests/timeline_recorder_test.cpp
    PRIVATE oa-media-director-planner oa-options)
  oa_add_module_test(media-director-planner tests/planner_test.cpp
    PRIVATE oa-media-director-planner oa-base-sha256 oa-options)
endif()
