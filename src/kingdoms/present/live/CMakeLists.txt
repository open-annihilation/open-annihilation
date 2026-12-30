# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The live picture of a Kingdoms battle: a refusal when the machine cannot
# draw that picture, and the turned picture's unit tests over the shared
# battle camera's projection.
oa_add_module_library(oa-kingdoms-present-live src/live.cpp
  PUBLIC oa-present-live-camera
  PRIVATE oa-kingdoms-present-core oa-kingdoms-sim-core oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-live tests/live_test.cpp
    PRIVATE oa-kingdoms-present-live oa-app-shell-includes oa-ui-key-bindings
      oa-kingdoms-present-core oa-test-support oa-options)

  # These drive the running battle. The camera checks skip when the machine
  # has no graphics device. The picture checks keep the dummy driver.
  if(Python3_EXECUTABLE AND TARGET oa-game AND IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
    add_test(NAME kingdoms-present-live-camera-pose
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_live_camera.py
              pose $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-camera-pick
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_live_camera.py
              pick $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-camera-digest
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_live_camera.py
              digest $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-camera-refuse
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_live_camera.py
              refuse $<TARGET_FILE:oa-game>)
    # The dummy driver stays set, so these draw through the CPU depth picture
    # on a machine with no graphics device and do not skip.
    add_test(NAME kingdoms-present-live-picture-base
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              base $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-ground
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              ground $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-tall
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              tall $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-pick
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              pick $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-zoom
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              zoom $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-reach
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              reach $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-scenery
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              scenery $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-edge
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              edge $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-wake
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              wake $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-fail
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              fail $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-glow
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              glow $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-picture-tap
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_turned_picture.py
              tap $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-full-turn
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_full_turn.py
              $<TARGET_FILE:oa-game>)
    add_test(NAME kingdoms-present-live-camera-stops
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_full_turn.py
              $<TARGET_FILE:oa-game> stops)
    set_tests_properties(
      kingdoms-present-live-camera-pose
      kingdoms-present-live-camera-pick
      kingdoms-present-live-camera-digest
      kingdoms-present-live-camera-refuse
      PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180)
    set_tests_properties(
      kingdoms-present-live-picture-base
      kingdoms-present-live-picture-ground
      kingdoms-present-live-picture-tall
      kingdoms-present-live-picture-pick
      kingdoms-present-live-picture-zoom
      kingdoms-present-live-picture-reach
      kingdoms-present-live-picture-scenery
      kingdoms-present-live-picture-edge
      kingdoms-present-live-picture-wake
      kingdoms-present-live-picture-fail
      kingdoms-present-live-picture-glow
      kingdoms-present-live-picture-tap
      PROPERTIES TIMEOUT 300)
    set_tests_properties(kingdoms-present-live-full-turn PROPERTIES TIMEOUT 300 PROCESSORS 4)
    set_tests_properties(kingdoms-present-live-camera-stops PROPERTIES TIMEOUT 300 PROCESSORS 2)
    set_property(TEST
      kingdoms-present-live-camera-pose
      kingdoms-present-live-camera-pick
      kingdoms-present-live-camera-digest
      kingdoms-present-live-camera-refuse
      kingdoms-present-live-picture-base
      kingdoms-present-live-picture-ground
      kingdoms-present-live-picture-tall
      kingdoms-present-live-picture-pick
      kingdoms-present-live-picture-zoom
      kingdoms-present-live-picture-reach
      kingdoms-present-live-picture-scenery
      kingdoms-present-live-picture-edge
      kingdoms-present-live-picture-wake
      kingdoms-present-live-picture-fail
      kingdoms-present-live-picture-glow
      kingdoms-present-live-picture-tap
      kingdoms-present-live-full-turn
      kingdoms-present-live-camera-stops
      APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
  endif()
endif()
