# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The OA layer (README.md): Open Annihilation's own screens over a game, the
# places of its windows and overlays, and the focus ring. It reaches the game
# and the engine only through the shell's two records
# (oa-app-shell-game-surface), and draws with SDL's renderer, so it is built
# where the window is.
if(OA_BUILD_PLATFORM)
  oa_add_module_library(oa-ui-oa-layer
    src/arrange.cpp
    src/challenge_screen.cpp
    src/family_ring.cpp
    src/first_run_screen.cpp
    src/front_buttons.cpp
    src/check_notes.cpp
    src/key_editor_screen.cpp
    src/key_file_dialog.cpp
    src/key_services.cpp
    src/key_use.cpp
    src/keys_overlay_screen.cpp
    src/language_notice.cpp
    src/library_actions.cpp
    src/library_screen.cpp
    src/oa_layer.cpp
    src/overlays.cpp
    src/picker_lists.cpp
    src/registry_screen.cpp
    src/room_packages.cpp
    src/setup_pickers.cpp
    src/window_placement.cpp)
  # The system's file dialog is the build's to offer.
  target_compile_definitions(oa-ui-oa-layer PRIVATE
    "OA_NATIVE_FOLDER_DIALOG=$<BOOL:${OA_NATIVE_FOLDER_DIALOG}>")
  # The keyboard's shape: Carbon names it on macOS, and elsewhere it is a
  # guess from the keys that print.
  if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    enable_language(OBJCXX)
    target_sources(oa-ui-oa-layer PRIVATE src/keyboard_shape_mac.mm)
    set_source_files_properties(src/keyboard_shape_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_target_properties(oa-ui-oa-layer PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
    target_link_libraries(oa-ui-oa-layer PRIVATE "-framework Carbon")
  else()
    target_sources(oa-ui-oa-layer PRIVATE src/keyboard_shape.cpp)
  endif()
  # The pickers' lists (picker_lists.hpp) hand out the catalogue snapshot and
  # the download queue of oa-app-content, which the game surface's records
  # carry, and the two pickers' models.
  target_link_libraries(oa-ui-oa-layer PUBLIC oa-app-shell-game-surface oa-ui-display-layout
    oa-ui-engine-settings oa-ui-kit oa-ui-pad-controls
    oa-ui-screen-registry oa-platform-text-font SDL3::SDL3
    oa-ui-mutator-picker oa-ui-brain-picker oa-ui-library oa-ui-first-run oa-data-brain-library
    oa-data-mutator-library oa-data-mutators oa-data-catalogue oa-formats-oamut
    oa-formats-oabrain
    PRIVATE oa-data-input-actions oa-data-key-library oa-data-languages oa-platform-shims
    oa-platform-locale oa-present-game-text oa-present-renderer
    oa-ui-key-bindings oa-ui-key-editor oa-ui-paint oa-ui-game-switch oa-formats-oamod
    oa-formats-url oa-data-registry oa-base-signing oa-options)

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

    # USE on a key layout in the Library, and its Undo, over a made-up game:
    # the preferences, the player's own changes, the helpers and the notice.
    add_executable(oa-ui-oa-layer-key-use-test tests/key_use_test.cpp)
    target_link_libraries(oa-ui-oa-layer-key-use-test PRIVATE oa-ui-oa-layer oa-ui-library
      oa-ui-key-bindings oa-data-key-library oa-test-support oa-options)
    add_test(NAME app-key-use COMMAND oa-ui-oa-layer-key-use-test)
    set_tests_properties(app-key-use PROPERTIES TIMEOUT 30)

    # GET, GET WITH, UPDATE, UPDATE ALL and USE on a key layout in the
    # Library, over a made-up game's queue, preferences and questions.
    add_executable(oa-ui-oa-layer-library-actions-test tests/library_actions_test.cpp)
    target_link_libraries(oa-ui-oa-layer-library-actions-test PRIVATE oa-ui-oa-layer
      oa-ui-library oa-ui-key-bindings oa-test-support oa-options)
    add_test(NAME app-library-actions COMMAND oa-ui-oa-layer-library-actions-test)
    set_tests_properties(app-library-actions PROPERTIES TIMEOUT 30)

    # The setup's buttons and the two pickers over a made-up game and its
    # feeds: the Mutators button and a seat's brain button each open their
    # picker, USE THESE and USE THIS hand the choice to the game, and a game
    # that reports no setup, or a place of no size, has no button. No object
    # of a game's runtime is linked.
    add_executable(oa-ui-oa-layer-setup-pickers-test tests/setup_pickers_test.cpp)
    target_link_libraries(oa-ui-oa-layer-setup-pickers-test PRIVATE oa-ui-oa-layer
      oa-ui-mutator-picker oa-ui-brain-picker oa-app-content oa-app-package-install
      oa-data-catalogue SDL3::SDL3 oa-test-support oa-options)
    oa_copy_text_fonts(oa-ui-oa-layer-setup-pickers-test
      "$<TARGET_FILE_DIR:oa-ui-oa-layer-setup-pickers-test>")
    add_test(NAME app-setup-pickers COMMAND oa-ui-oa-layer-setup-pickers-test)
    set_tests_properties(app-setup-pickers PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
  endif()
endif()
