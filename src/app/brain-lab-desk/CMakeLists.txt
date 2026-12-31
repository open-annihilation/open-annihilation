# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Brain Lab over a running game (README.md): its setup screen, its panels, the
# clock, the editor, reloads, replays and drawing. The game answers its
# questions (hooks.hpp). Its screens are on the OA layer, so it is built where
# the window is.
if(OA_BUILD_PLATFORM)
  add_library(oa-app-brain-lab-desk
    src/desk.cpp
    src/drawing.cpp
    src/editor.cpp
    src/panels_screen.cpp
    src/pause.cpp
    src/reload.cpp
    src/setup_screen.cpp src/start_words.cpp)
  add_library(oa::app::brain_lab_desk ALIAS oa-app-brain-lab-desk)
  target_include_directories(oa-app-brain-lab-desk PUBLIC include)
  target_compile_features(oa-app-brain-lab-desk PUBLIC cxx_std_20)
  target_link_libraries(oa-app-brain-lab-desk
    PUBLIC oa-app-brain-lab oa-app-brain-package oa-app-shell oa-data-script-host oa-sim-brains
      oa-ui-brain-picker oa-ui-kit oa-ui-oa-layer
    PRIVATE oa-app-brain-match oa-data-languages oa-options oa-platform-shims oa-ui-library
      oa-ui-pad-controls SDL3::SDL3)
endif()
