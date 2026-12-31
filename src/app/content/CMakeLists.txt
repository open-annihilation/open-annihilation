# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The installed map and campaign indexes and the layers shared by both games.
oa_add_module_library(oa-app-content-maps src/map_packs.cpp src/campaign_packs.cpp
  PUBLIC oa-data-map-pack oa-data-map-fit oa-formats-hpi
  PRIVATE oa-app-package-install oa-platform-preferences oa-app-shell-user-folder oa-base-sha256
    oa-data-content-bundles oa-data-languages oa-formats-ota oa-platform-shims oa-options)

# Registries in effect, their cached catalogues and the worker that refreshes
# them, which installed packages a catalogue has a newer release of, the
# player's edits to the registries, the download settings kept in
# preferences, the download queue, what joins it to the installer, and the
# packages' badge pictures, and the cards the setup's language step shows.
# No SDL.
# The game does not read a registry's download counts.
oa_add_module_library(oa-app-content src/service.cpp src/worker.cpp src/refresh.cpp src/cache.cpp
  src/updates.cpp src/registries_edit.cpp src/settings.cpp src/download_api.cpp src/download.cpp
  src/demo_download.cpp src/library.cpp src/library_packages.cpp src/package_changes.cpp
  src/mod_checks.cpp src/pictures.cpp src/session.cpp src/room_packages.cpp src/save_notes.cpp
  src/expansion.cpp src/offers.cpp src/language_cards.cpp src/language_step.cpp)
target_include_directories(oa-app-content PRIVATE src)
# pictures.hpp hands over the badge oa-app-mod-profile decodes (read_mod_badge).
target_link_libraries(oa-app-content
  PUBLIC oa-app-shell-includes oa-data-registry oa-data-catalogue oa-netgame-http oa-formats-url oa-options
    oa-app-package-install oa-platform-preferences oa-ui-engine-settings oa-app-mod-profile
    oa-app-game-files-folder oa-ui-game-files oa-ui-library oa-ui-first-run
    oa-data-mutators oa-data-mutator-library oa-data-brain-library oa-data-key-library oa-ui-key-bindings
    oa-formats-oamut oa-formats-oabrain oa-formats-oakeys oa-data-input-actions
  PRIVATE oa-data-saves oa-ui-map-previews oa-ui-brain-picker oa-app-brain-package oa-sim-brains oa-data-script-host oa-app-game-files oa-data-languages oa-formats-oamod oa-formats-json oa-platform-shims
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
  # A made-up campaign for each game: listed, blocked by what it needs, and
  # shown to the game through the pack layer.
  oa_add_module_test(app-content-campaigns tests/campaign_packs_test.cpp
    PRIVATE oa-app-content-maps oa-formats-hpi oa-data-map-pack oa-test-support oa-options)
  set_tests_properties(app-content-campaigns PROPERTIES TIMEOUT 30)

  # The Library's offline check serves the same signed listing as Game files.
  add_library(oa-app-content-demo-fixture INTERFACE)
  add_library(oa::app::content_demo_fixture ALIAS oa-app-content-demo-fixture)
  target_include_directories(oa-app-content-demo-fixture INTERFACE tests)

  oa_add_module_test(app-content-refresh-rules tests/refresh_rules_test.cpp
    PRIVATE oa-app-content oa-test-support)
  set_tests_properties(app-content-refresh-rules PROPERTIES TIMEOUT 30)

  oa_add_module_test(app-content-settings tests/settings_test.cpp
    PRIVATE oa-app-content oa-test-support)
  set_tests_properties(app-content-settings PROPERTIES TIMEOUT 30)

  oa_add_module_test(app-content tests/service_test.cpp
    PRIVATE oa-app-content oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads
      oa-test-support)
  set_tests_properties(app-content PROPERTIES TIMEOUT 120)

  # Installed packages matched to catalogue releases, the updates that follow,
  # and a roll back that brings the older origin record back. No network.
  oa_add_module_test(app-content-updates tests/updates_test.cpp
    PRIVATE oa-app-content oa-app-package-install oa-formats-zip oa-base-sha256 oa-data-mod-profile
      oa-platform-shims ZLIB::ZLIB oa-test-support oa-options)
  set_tests_properties(app-content-updates PROPERTIES TIMEOUT 60)

  oa_add_module_test(app-content-registries tests/registries_edit_test.cpp
    PRIVATE oa-app-content oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads
      oa-test-support)
  # The wait is the check's connect, idle, descriptor and catalogue limits
  # plus a margin (see registries_edit_test.cpp), so the harness limit sits
  # above that one wait.
  set_tests_properties(app-content-registries PROPERTIES TIMEOUT 300)

  # The download API's bodies, and the queue against a local fixture.
  oa_add_module_test(app-content-download-api tests/download_api_test.cpp
    PRIVATE oa-app-content oa-test-support)
  set_tests_properties(app-content-download-api PROPERTIES TIMEOUT 30)

  oa_add_module_test(app-content-downloads tests/download_test.cpp
    PRIVATE oa-app-content oa-netgame-http-fixture oa-base-signing oa-base-sha256 oa-base-threads
      oa-test-support)
  set_tests_properties(app-content-downloads PROPERTIES TIMEOUT 180)

  oa_add_module_test(app-content-demo tests/demo_download_test.cpp
    PRIVATE oa-app-content oa-app-game-files oa-netgame-http-fixture oa-base-signing oa-base-sha256
      oa-base-threads oa-base-bytes oa-platform-shims oa-formats-pe-test-image oa-formats-zip
      oa-test-support)
  set_tests_properties(app-content-demo PROPERTIES TIMEOUT 180)

  oa_add_module_test(app-content-library tests/library_test.cpp
    PRIVATE oa-app-content oa-test-support)

  # A Kingdoms mod and a Kingdoms map pack installed, enabled, disabled and
  # removed through the Library the shell fills, and the same packages on
  # the menu's Library once that menu is showing Kingdoms.
  oa_add_module_test(app-content-library-packages tests/library_packages_test.cpp
    PRIVATE oa-app-content oa-app-package-install oa-app-package-install-held-files oa-formats-zip
      oa-data-map-pack oa-ui-settings oa-ui-kit oa-platform-preferences oa-test-support ZLIB::ZLIB
      oa-app-game-files-kingdoms)
  set_tests_properties(app-content-library-packages PROPERTIES TIMEOUT 60)

  # The language step's cards and the note over them. No network.
  oa_add_module_test(app-content-language-cards tests/language_cards_test.cpp
    PRIVATE oa-app-content oa-ui-first-run oa-data-languages oa-test-support)
  set_tests_properties(app-content-language-cards PROPERTIES TIMEOUT 30)

  # The badge pictures against a local fixture: a good one, a wrong hash, a
  # file too large, one the server lacks, one the folder holds read with no
  # request, and none fetched while a match runs.
  oa_add_module_test(app-content-pictures tests/pictures_test.cpp
    PRIVATE oa-app-content oa-app-mod-profile oa-netgame-http-fixture oa-formats-png oa-base-sha256
      oa-test-support oa-options)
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
