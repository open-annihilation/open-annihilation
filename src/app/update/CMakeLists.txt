# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# This build's version and package id, when a new release is due, the
# worker that fetches the signed engine feed, the report of a check, the
# download, the update centre's state and words, the player's choices, and
# the plan, state and receipt files the game and the helper share. No SDL.
oa_add_module_library(oa-app-update src/build.cpp src/centre.cpp src/check.cpp src/checker.cpp
  src/choices.cpp src/download.cpp src/offer.cpp src/ping.cpp src/plan.cpp src/receipt.cpp
  src/route.cpp
  PUBLIC oa-data-engine-feed oa-data-registry oa-formats-oamod oa-platform-preferences oa-options
    oa-ui-library
  PRIVATE oa-app-shell-includes oa-netgame-http oa-base-threads oa-platform-shims oa-base-sha256
    oa-formats-json oa-ui-engine-settings)
if(APPLE)
  # The running app's signing team. The helper does its own check of the new bundle.
  target_link_libraries(oa-app-update PRIVATE "-framework Security" "-framework CoreFoundation")
endif()
# The root's per-source definitions do not reach a subdirectory target.
# OA_SELF_UPDATE is public: every target that includes build.hpp reads it.
# The packager strings are private to this file. \ and " are escaped so a
# quoted definition stays one definition.
target_compile_definitions(oa-app-update PUBLIC "OA_SELF_UPDATE=${oa_OA_SELF_UPDATE_value}")
string(REPLACE "\\" "\\\\" oa_packager_name_quoted "${OA_PACKAGER_NAME}")
string(REPLACE "\"" "\\\"" oa_packager_name_quoted "${oa_packager_name_quoted}")
string(REPLACE "\\" "\\\\" oa_packager_command_quoted "${OA_PACKAGER_UPDATE_COMMAND}")
string(REPLACE "\"" "\\\"" oa_packager_command_quoted "${oa_packager_command_quoted}")
set_property(SOURCE src/build.cpp APPEND PROPERTY COMPILE_DEFINITIONS
  "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
  "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\""
  "OA_PACKAGER_NAME=\"${oa_packager_name_quoted}\""
  "OA_PACKAGER_UPDATE_COMMAND=\"${oa_packager_command_quoted}\"")

if(OA_BUILD_PLATFORM)
  # The way of a new release in a running game, on its OA layer and in its
  # Settings: the schedule of the checks, the question, the update centre, the
  # install and the count of unconfirmed starts. ShellUpdates runs it for a
  # game that leaves its updates to the shell.
  add_library(oa-app-update-flow src/flow_check.cpp src/flow_install.cpp src/flow_question.cpp
    src/schedule.cpp src/shell_updates.cpp src/start_count.cpp)
  add_library(oa::app::update_flow ALIAS oa-app-update-flow)
  target_compile_definitions(oa-app-update-flow PRIVATE
    "OA_PROCESS_SPAWNING=$<BOOL:${OA_PROCESS_SPAWNING}>")
  target_link_libraries(oa-app-update-flow
    PUBLIC oa-app-update oa-app-shell-includes oa-ui-engine-settings oa-ui-game-switch oa-ui-kit
      oa-ui-oa-layer
    PRIVATE oa-app-content oa-app-game-files oa-app-shell-user-folder oa-data-languages
      oa-platform-shims oa-ui-first-run oa-ui-library SDL3::SDL3)
endif()

if(BUILD_TESTING)
  oa_add_module_test(app-update-build tests/build_test.cpp
    PRIVATE oa-app-update oa-app-shell-includes oa-test-support)
  set_property(SOURCE tests/build_test.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
    "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")
  set_tests_properties(app-update-build PROPERTIES TIMEOUT 60)

  oa_add_module_test(app-update-check tests/check_test.cpp
    PRIVATE oa-app-update oa-netgame-http oa-netgame-http-fixture oa-base-signing oa-base-sha256
      oa-data-catalogue oa-base-threads oa-test-support)
  set_tests_properties(app-update-check PROPERTIES TIMEOUT 60)

  oa_add_module_test(app-update-ping tests/ping_test.cpp
    PRIVATE oa-app-update oa-netgame-http-fixture oa-base-threads oa-test-support)
  set_tests_properties(app-update-ping PROPERTIES TIMEOUT 60)

  oa_add_module_test(app-update-offer tests/offer_test.cpp
    PRIVATE oa-app-update oa-app-shell-includes oa-test-support)
  set_tests_properties(app-update-offer PROPERTIES TIMEOUT 30)

  oa_add_module_test(app-update-plan tests/plan_test.cpp
    PRIVATE oa-app-update oa-test-support oa-options)
  set_tests_properties(app-update-plan PROPERTIES TIMEOUT 30)

  oa_add_module_test(app-update-download tests/download_test.cpp
    PRIVATE oa-app-update oa-netgame-http oa-netgame-http-fixture oa-base-sha256 oa-test-support)
  set_tests_properties(app-update-download PROPERTIES TIMEOUT 60)

  oa_add_module_test(app-update-route tests/route_test.cpp PRIVATE oa-app-update oa-test-support)
  set_tests_properties(app-update-route PROPERTIES TIMEOUT 60)

  oa_add_module_test(app-update-centre tests/centre_test.cpp PRIVATE oa-app-update oa-test-support)
  set_tests_properties(app-update-centre PROPERTIES TIMEOUT 30)

  oa_add_module_test(app-update-receipt tests/receipt_test.cpp
    PRIVATE oa-app-update oa-test-support)
  set_tests_properties(app-update-receipt PROPERTIES TIMEOUT 30)

  if(WIN32)
    foreach(target oa-app-update-build-test oa-app-update-check-test oa-app-update-offer-test
        oa-app-update-plan-test oa-app-update-download-test oa-app-update-route-test
        oa-app-update-centre-test oa-app-update-receipt-test)
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:${target}>"
          "-DDEST=$<TARGET_FILE_DIR:${target}>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
    endforeach()
  endif()
endif()
