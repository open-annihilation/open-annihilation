# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The OA layer (README.md): Open Annihilation's own screens over a game, the
# places of its windows and overlays, and the focus ring. It reaches the game
# and the engine only through the shell's two records
# (oa-app-shell-game-surface), and draws with SDL's renderer, so it is built
# where the window is.
if(OA_BUILD_PLATFORM)
  add_library(oa-ui-oa-layer
    src/arrange.cpp
    src/family_ring.cpp
    src/front_buttons.cpp
    src/library_screen.cpp
    src/oa_layer.cpp
    src/overlays.cpp
    src/window_placement.cpp)
  add_library(oa::ui::oa_layer ALIAS oa-ui-oa-layer)
  target_include_directories(oa-ui-oa-layer PUBLIC include)
  target_compile_features(oa-ui-oa-layer PUBLIC cxx_std_20)
  target_link_libraries(oa-ui-oa-layer PUBLIC oa-app-shell-game-surface oa-ui-display-layout
    oa-ui-engine-settings oa-ui-frontend-renderer oa-ui-kit oa-ui-pad-controls
    oa-ui-screen-registry oa-platform-text-font SDL3::SDL3
    PRIVATE oa-data-input-actions oa-data-languages oa-platform-shims oa-present oa-present-renderer
    oa-ui-key-bindings oa-ui-key-editor oa-ui-library oa-ui-paint oa-ui-settings oa-options)

  if(BUILD_TESTING)
    # The Window size choice, the places of the windows that move (their
    # preference keys, kept on screen, snapped, dragged, held by a finger and
    # moved by a key) and the in-match Settings measured on the whole window,
    # against the resolution table.
    add_executable(oa-ui-oa-layer-window-placement-test tests/window_placement_test.cpp)
    target_link_libraries(oa-ui-oa-layer-window-placement-test PRIVATE oa-ui-oa-layer
      oa-test-support oa-options)
    add_test(NAME app-window-placement COMMAND oa-ui-oa-layer-window-placement-test)
    set_tests_properties(app-window-placement PROPERTIES TIMEOUT 30)

    # The places of the overlays Arrange overlays moves: their keys and values
    # for each size class, the 8-point grid from the nearest edge or the
    # centre, a drag, an arrow, the handles, Reset, and none off the
    # overlays' area nor over the side column. The focus ring's pixels too.
    add_executable(oa-ui-oa-layer-overlays-test tests/overlays_test.cpp)
    target_link_libraries(oa-ui-oa-layer-overlays-test PRIVATE oa-ui-oa-layer oa-ui-paint
      oa-test-support oa-options)
    add_test(NAME app-overlay-placement COMMAND oa-ui-oa-layer-overlays-test)
    set_tests_properties(app-overlay-placement PROPERTIES TIMEOUT 30)
  endif()
endif()
