# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The installed map index and the checked layer shared by both games.
add_library(oa-app-content-maps src/map_packs.cpp)
add_library(oa::app::content_maps ALIAS oa-app-content-maps)
target_include_directories(oa-app-content-maps PUBLIC include)
target_compile_features(oa-app-content-maps PUBLIC cxx_std_20)
target_link_libraries(oa-app-content-maps PUBLIC oa-data-map-pack oa-data-map-fit oa-formats-hpi
  PRIVATE oa-app-package-install oa-platform-preferences oa-app-shell-user-folder oa-base-sha256
    oa-data-content-bundles oa-formats-ota oa-platform-shims oa-options)

# Registries in effect, their cached catalogues and the worker that refreshes
# them, which installed packages a catalogue has a newer release of, the
# player's edits to the registries, the download settings kept in
# preferences, the download queue, what joins it to the installer, and the
# packages' badge pictures, and the cards the setup's language step shows.
# No SDL.
# The game does not read a registry's download counts.
add_library(oa-app-content src/service.cpp src/worker.cpp src/refresh.cpp src/cache.cpp
  src/updates.cpp src/registries_edit.cpp src/settings.cpp src/download_api.cpp
  src/download.cpp src/demo_download.cpp src/library.cpp src/library_packages.cpp src/package_changes.cpp src/mod_checks.cpp src/pictures.cpp
  src/session.cpp src/room_packages.cpp src/save_notes.cpp src/expansion.cpp src/offers.cpp src/language_cards.cpp)
add_library(oa::app::content ALIAS oa-app-content)
target_include_directories(oa-app-content PUBLIC include)
target_include_directories(oa-app-content PRIVATE src)
target_compile_features(oa-app-content PUBLIC cxx_std_20)
# pictures.hpp hands over the badge oa-app-mod-profile decodes (read_mod_badge).
target_link_libraries(oa-app-content
  PUBLIC oa-app-shell-includes oa-data-registry oa-data-catalogue oa-netgame-http oa-formats-url oa-options
    oa-app-package-install oa-platform-preferences oa-ui-engine-settings oa-app-mod-profile
    oa-app-game-directory oa-ui-game-files oa-ui-library oa-ui-first-run
    oa-data-mutators oa-data-mutator-library oa-data-brain-library oa-data-key-library oa-ui-key-bindings
    oa-formats-oamut oa-formats-oabrain oa-formats-oakeys oa-data-input-actions
  PRIVATE oa-data-saves oa-ui-brain-picker oa-app-brain-package oa-sim-brains oa-data-script-host oa-app-game-files oa-data-languages oa-formats-oamod oa-formats-json oa-platform-shims
    oa-base-sha256 oa-base-signing oa-base-threads oa-app-shell-user-folder oa-data-mod-profile oa-data-content-bundles
    oa-data-map-pack oa-platform-random)
set_property(SOURCE src/updates.cpp src/download_api.cpp APPEND PROPERTY COMPILE_DEFINITIONS
  "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")

# The Library uses the package key API to download recordings.
if(OA_BUILD_PLATFORM)
  add_library(oa-app-content-replays src/replay_feed.cpp)
  add_library(oa::app::content_replays ALIAS oa-app-content-replays)
  target_link_libraries(oa-app-content-replays
    PUBLIC oa-app-content oa-ui-replay-shelf oa-ui-oa-layer oa-data-replays oa-ui-library
    PRIVATE oa-netgame-http oa-platform-shims oa-base-sha256 oa-base-text oa-base-threads oa-formats-url)
endif()

if(BUILD_TESTING)
  # The Library's offline check serves the same signed listing as Game files.
  add_library(oa-app-content-demo-fixture INTERFACE)
  add_library(oa::app::content_demo_fixture ALIAS oa-app-content-demo-fixture)
  target_include_directories(oa-app-content-demo-fixture INTERFACE tests)

  add_executable(oa-app-content-refresh-rules-test tests/refresh_rules_test.cpp)
  target_link_libraries(oa-app-content-refresh-rules-test PRIVATE oa-app-content oa-test-support)
  add_test(NAME app-content-refresh-rules COMMAND oa-app-content-refresh-rules-test)
  set_tests_properties(app-content-refresh-rules PROPERTIES TIMEOUT 30)

  add_executable(oa-app-content-settings-test tests/settings_test.cpp)
  target_link_libraries(oa-app-content-settings-test PRIVATE oa-app-content oa-test-support)
  add_test(NAME app-content-settings COMMAND oa-app-content-settings-test)
  set_tests_properties(app-content-settings PROPERTIES TIMEOUT 30)

  add_executable(oa-app-content-test tests/service_test.cpp)
  target_link_libraries(oa-app-content-test
    PRIVATE oa-app-content oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads
      oa-test-support)
  add_test(NAME app-content COMMAND oa-app-content-test)
  set_tests_properties(app-content PROPERTIES TIMEOUT 120)

  # Installed packages matched to catalogue releases, the updates that follow,
  # and a roll back that brings the older origin record back. No network.
  add_executable(oa-app-content-updates-test tests/updates_test.cpp)
  target_link_libraries(oa-app-content-updates-test
    PRIVATE oa-app-content oa-app-package-install oa-formats-zip oa-base-sha256
      oa-data-mod-profile oa-platform-shims ZLIB::ZLIB oa-test-support oa-options)
  add_test(NAME app-content-updates COMMAND oa-app-content-updates-test)
  set_tests_properties(app-content-updates PROPERTIES TIMEOUT 60)

  add_executable(oa-app-content-registries-test tests/registries_edit_test.cpp)
  target_link_libraries(oa-app-content-registries-test
    PRIVATE oa-app-content oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads
      oa-test-support)
  add_test(NAME app-content-registries COMMAND oa-app-content-registries-test)
  # The wait is the check's connect, idle, descriptor and catalogue limits
  # plus a margin (see registries_edit_test.cpp), so the harness limit sits
  # above that one wait.
  set_tests_properties(app-content-registries PROPERTIES TIMEOUT 300)

  # The download API's bodies, and the queue against a local fixture.
  add_executable(oa-app-content-download-api-test tests/download_api_test.cpp)
  target_link_libraries(oa-app-content-download-api-test PRIVATE oa-app-content oa-test-support)
  add_test(NAME app-content-download-api COMMAND oa-app-content-download-api-test)
  set_tests_properties(app-content-download-api PROPERTIES TIMEOUT 30)

  add_executable(oa-app-content-downloads-test tests/download_test.cpp)
  target_link_libraries(oa-app-content-downloads-test
    PRIVATE oa-app-content oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads
      oa-test-support)
  add_test(NAME app-content-downloads COMMAND oa-app-content-downloads-test)
  set_tests_properties(app-content-downloads PROPERTIES TIMEOUT 180)

  add_executable(oa-app-content-demo-test tests/demo_download_test.cpp)
  target_link_libraries(oa-app-content-demo-test PRIVATE oa-app-content oa-app-game-files
    oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads oa-base-bytes
    oa-platform-shims oa-formats-pe-test-image oa-formats-zip oa-test-support)
  add_test(NAME app-content-demo COMMAND oa-app-content-demo-test)
  set_tests_properties(app-content-demo PROPERTIES TIMEOUT 180)

  add_executable(oa-app-content-library-test tests/library_test.cpp)
  target_link_libraries(oa-app-content-library-test PRIVATE oa-app-content oa-test-support)
  add_test(NAME app-content-library COMMAND oa-app-content-library-test)

  # A Kingdoms mod and a Kingdoms map pack installed, enabled, disabled and
  # removed through the Library the shell fills, and the same packages on
  # the menu's Library once that menu is showing Kingdoms.
  add_executable(oa-app-content-library-packages-test tests/library_packages_test.cpp)
  target_link_libraries(oa-app-content-library-packages-test
    PRIVATE oa-app-content oa-app-package-install oa-app-package-install-held-files
      oa-formats-zip oa-data-map-pack
      oa-ui-settings oa-ui-kit oa-platform-preferences oa-test-support ZLIB::ZLIB)
  target_link_libraries(oa-app-content-library-packages-test
    PRIVATE oa-app-kingdoms-files oa-app-netgame-options oa-app-game-options)
  add_test(NAME app-content-library-packages COMMAND oa-app-content-library-packages-test)
  set_tests_properties(app-content-library-packages PROPERTIES TIMEOUT 60)

  # The language step's cards and the note over them. No network.
  add_executable(oa-app-content-language-cards-test tests/language_cards_test.cpp)
  target_link_libraries(oa-app-content-language-cards-test
    PRIVATE oa-app-content oa-ui-first-run oa-data-languages oa-test-support)
  add_test(NAME app-content-language-cards COMMAND oa-app-content-language-cards-test)
  set_tests_properties(app-content-language-cards PROPERTIES TIMEOUT 30)

  if(TARGET oa-app-startup-windows)
    add_executable(oa-app-content-demo-screens-test tests/demo_screens_test.cpp)
    target_link_libraries(oa-app-content-demo-screens-test PRIVATE oa-app-content
      oa-app-startup-windows oa-app-shell-input oa-formats-png
      oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads oa-base-bytes
      oa-platform-shims oa-formats-pe-test-image oa-formats-zip oa-test-support SDL3::SDL3)
    oa_copy_text_fonts(oa-app-content-demo-screens-test "$<TARGET_FILE_DIR:oa-app-content-demo-screens-test>")
    add_test(NAME app-content-demo-screens COMMAND oa-app-content-demo-screens-test)
    set_tests_properties(app-content-demo-screens PROPERTIES TIMEOUT 120
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    if(WIN32)
      add_custom_command(TARGET oa-app-content-demo-screens-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-content-demo-screens-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-content-demo-screens-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()

    # What each game's row tells the start-up: which demo a start plays, and
    # what the game files screen leaves out. Kingdoms' places, copied and
    # checked through its row.
    add_executable(oa-app-game-rows-test tests/game_rows_test.cpp)
    target_link_libraries(oa-app-game-rows-test PRIVATE oa-app-startup-windows
      oa-app-content oa-platform-shims oa-test-support SDL3::SDL3)
    add_test(NAME app-game-rows COMMAND oa-app-game-rows-test)
    if(WIN32)
      add_custom_command(TARGET oa-app-game-rows-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-game-rows-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-game-rows-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()

    # What Settings' Game Content says of a game that is installed and not in
    # the player's copy, by itself and after the copy was checked.
    add_executable(oa-app-game-content-rows-test tests/game_content_rows_test.cpp)
    target_link_libraries(oa-app-game-content-rows-test PRIVATE oa-app-startup-windows
      oa-app-content oa-ui-game-switch oa-test-support SDL3::SDL3)
    add_test(NAME app-game-content-rows COMMAND oa-app-game-content-rows-test)
    if(WIN32)
      add_custom_command(TARGET oa-app-game-content-rows-test POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:oa-app-game-content-rows-test>"
          "-DDEST=$<TARGET_FILE_DIR:oa-app-game-content-rows-test>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endif()
  endif()

  # The badge pictures against a local fixture: a good one, a wrong hash, a
  # file too large, one the server lacks, one the folder holds read with no
  # request, and none fetched while a match runs.
  add_executable(oa-app-content-pictures-test tests/pictures_test.cpp)
  target_link_libraries(oa-app-content-pictures-test
    PRIVATE oa-app-content oa-app-mod-profile oa-netgame-http-fixture oa-formats-png
      oa-base-sha256 oa-test-support oa-options)
  add_test(NAME app-content-pictures COMMAND oa-app-content-pictures-test)
  set_tests_properties(app-content-pictures PROPERTIES TIMEOUT 60)

  if(WIN32)
    foreach(target oa-app-content-refresh-rules-test oa-app-content-settings-test
        oa-app-content-test oa-app-content-updates-test oa-app-content-registries-test
        oa-app-content-download-api-test oa-app-content-downloads-test
        oa-app-content-demo-test oa-app-content-library-test
        oa-app-content-library-packages-test oa-app-content-pictures-test
        oa-app-content-language-cards-test)
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:${target}>"
          "-DDEST=$<TARGET_FILE_DIR:${target}>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endforeach()
  endif()
endif()
