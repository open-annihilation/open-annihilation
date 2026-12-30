# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The module's headers with no link to its library, for those that name their
# types and call nothing.
add_library(oa-app-startup-includes INTERFACE)
add_library(oa::app::startup_includes ALIAS oa-app-startup-includes)
target_include_directories(oa-app-startup-includes INTERFACE include)
target_link_libraries(oa-app-startup-includes INTERFACE oa-app-shell-includes)

if(OA_BUILD_PLATFORM)
  # The windows and facts of a start, before and between the games: finding or
  # locating a game, the Game files screen, the first set-up, the progress
  # dialog, the settings read before the window opens and the graphics card.
  add_library(oa-app-startup-windows STATIC src/copy_progress.cpp src/folder_chooser_screen.cpp
    src/game_content_rows.cpp src/game_directory_dialog.cpp src/game_files_dialog.cpp
    src/game_files_paint.cpp src/game_files_screen.cpp src/game_locate.cpp src/graphics_card.cpp
    src/launch_window.cpp src/library_demo_download.cpp src/long_work.cpp src/mod_install_watch.cpp
    src/player_folder.cpp src/setup_before_game.cpp src/start_settings.cpp src/window_handover.cpp src/window_pixels.cpp)
  if(OA_SELF_CHECKS)
    target_sources(oa-app-startup-windows PRIVATE src/game_files_check.cpp)
  endif()
  add_library(oa::app::startup_windows ALIAS oa-app-startup-windows)
  # The Game files screen's header names the engine's version.
  target_compile_definitions(oa-app-startup-windows PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
    "OA_NATIVE_FOLDER_DIALOG=$<BOOL:${OA_NATIVE_FOLDER_DIALOG}>"
    "OA_TOUCH_FIRST=$<BOOL:${OA_TOUCH_FIRST}>")
  target_link_libraries(oa-app-startup-windows
    PUBLIC oa-app-startup-includes oa-app-game-files-kingdoms oa-app-game-switch oa-app-shell-game
      oa-app-shell-window-surface oa-data-content-bundles oa-platform-display-modes
      oa-platform-preferences oa-platform-render-probe
      oa-present-renderer oa-ui-engine-settings oa-ui-first-run oa-ui-game-files oa-ui-kit
      oa-ui-library oa-ui-oa-layer oa-ui-paint SDL3::SDL3
    PRIVATE oa-app-automation-device-events oa-app-content oa-app-package-install
      oa-app-shell-input oa-app-shell-language-packs oa-app-shell-render-host oa-app-shell-screen
      oa-app-shell-user-folder oa-app-shell-web-address oa-app-shell-window-icon
      oa-base-text oa-base-threads oa-data-languages oa-formats-hpi oa-formats-png oa-platform-game-installs
      oa-platform-graphics-preference-user oa-platform-locale oa-platform-screen-reader oa-platform-text-font oa-present-output oa-ui-folder-chooser
      oa-ui-game-switch oa-ui-pad-controls oa-options)

  # The run of the games: which one a launch plays, the picker, the Library
  # between games, and Kingdoms' start. The program gives it the usual game's.
  add_library(oa-app-startup-run STATIC src/game_library.cpp src/game_picker_window.cpp
    src/host_display.cpp src/kingdoms_turn.cpp src/opened_files.cpp src/run_games.cpp
    src/setup_script.cpp)
  add_library(oa::app::startup_run ALIAS oa-app-startup-run)
  target_compile_definitions(oa-app-startup-run PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
    "OA_NATIVE_DENSITY_WINDOWS=$<BOOL:${OA_NATIVE_DENSITY_WINDOWS}>"
    "OA_TOUCH_FIRST=$<BOOL:${OA_TOUCH_FIRST}>")
  target_link_libraries(oa-app-startup-run
    PUBLIC oa-app-startup-windows oa-app-content oa-app-update-flow oa-app-shell-game
      oa-app-shell-render-host oa-ui-game-picker oa-ui-game-switch oa-ui-library oa-ui-settings
    PRIVATE oa-app-automation-device-events oa-app-automation-endpoint oa-app-package-install
      oa-app-shell-capture oa-app-shell-input oa-app-shell-picker
      oa-app-shell-user-folder oa-app-shell-window-icon oa-audio-output oa-base-threads oa-data-languages oa-platform-game-installs
      oa-platform-locale oa-platform-screen-reader oa-platform-text-font oa-ui-first-run
      oa-ui-kit oa-ui-paint oa-options)

  if(BUILD_TESTING)
    if(OA_SELF_CHECKS)
      set_source_files_properties(src/library_demo_download.cpp PROPERTIES
        COMPILE_DEFINITIONS OA_LIBRARY_DEMO_FIXTURE=1)
      target_link_libraries(oa-app-startup-windows PRIVATE oa-app-content-demo-fixture
        oa-netgame-http-fixture oa-formats-pe-test-image oa-test-support oa-base-bytes
        oa-base-sha256 oa-base-signing)
      add_executable(oa-app-library-demo-test src/library_demo_download.cpp
        tests/library_demo_download_test.cpp)
      target_link_libraries(oa-app-library-demo-test PRIVATE oa-app-content-demo-fixture
        oa-app-content oa-app-game-files oa-app-startup-includes oa-app-shell-user-folder
        oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads oa-base-bytes
        oa-platform-shims oa-formats-pe-test-image oa-formats-zip oa-test-support
        oa-ui-engine-settings oa-ui-library oa-options)
      add_test(NAME app-library-demo-download COMMAND oa-app-library-demo-test)
      set_tests_properties(app-library-demo-download PROPERTIES TIMEOUT 90)
    endif()

    oa_add_module_test(app-content-demo-screens tests/demo_screens_test.cpp
      $<TARGET_OBJECTS:oa-app-render-pattern>
      PRIVATE oa-app-content oa-app-content-demo-fixture oa-app-startup-windows oa-app-shell-input
        oa-formats-png oa-present-world-renderer oa-netgame-http-fixture oa-base-signing
        oa-base-sha256 oa-base-threads oa-base-bytes oa-platform-shims oa-formats-pe-test-image
        oa-formats-zip oa-test-support SDL3::SDL3)
    oa_copy_text_fonts(oa-app-content-demo-screens-test "$<TARGET_FILE_DIR:oa-app-content-demo-screens-test>")
    set_tests_properties(app-content-demo-screens PROPERTIES TIMEOUT 120
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    if(WIN32)
      add_custom_command(TARGET oa-app-content-demo-screens-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-content-demo-screens-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-content-demo-screens-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()

    # The Game files screen's parts and the progress dialog in each game's colours.
    oa_add_module_test(app-startup-tones tests/startup_tones_test.cpp
      $<TARGET_OBJECTS:oa-app-render-pattern>
      PRIVATE oa-app-startup-windows oa-app-content oa-base-sha256 oa-platform-shims
        oa-present-world-renderer oa-test-support SDL3::SDL3)
    oa_copy_text_fonts(oa-app-startup-tones-test "$<TARGET_FILE_DIR:oa-app-startup-tones-test>")
    if(WIN32)
      add_custom_command(TARGET oa-app-startup-tones-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-startup-tones-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-startup-tones-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()

    # Each game's row names the colours OA's screens are drawn in.
    oa_add_module_test(app-tone-for-game tests/tone_for_game_test.cpp
      $<TARGET_OBJECTS:oa-app-render-pattern>
      PRIVATE oa-app-startup-windows oa-app-content oa-platform-shims oa-present-world-renderer
        oa-test-support SDL3::SDL3)
    if(WIN32)
      add_custom_command(TARGET oa-app-tone-for-game-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-tone-for-game-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-tone-for-game-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()

    # What each game's row tells the start-up: which demo a start plays, and
    # what the game files screen leaves out. Kingdoms' places, copied and
    # checked through its row.
    oa_add_module_test(app-game-rows tests/game_rows_test.cpp
      $<TARGET_OBJECTS:oa-app-render-pattern>
      PRIVATE oa-app-startup-windows oa-present-world-renderer oa-app-content oa-platform-shims
        oa-test-support SDL3::SDL3)
    target_include_directories(oa-app-game-rows-test PRIVATE src)
    if(WIN32)
      add_custom_command(TARGET oa-app-game-rows-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-game-rows-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-game-rows-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()

    # What Settings' Game Content says of a game that is installed and not in
    # the player's copy, by itself and after the copy was checked.
    oa_add_module_test(app-game-content-rows tests/game_content_rows_test.cpp
      $<TARGET_OBJECTS:oa-app-render-pattern>
      PRIVATE oa-app-startup-windows oa-present-world-renderer oa-app-content oa-ui-game-switch
        oa-test-support SDL3::SDL3)
    if(WIN32)
      add_custom_command(TARGET oa-app-game-content-rows-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-game-content-rows-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-game-content-rows-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()
  endif()
endif()
