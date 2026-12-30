# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms load and save screens.
oa_add_module_library(oa-kingdoms-ui-screens-loadsave src/loadsave.cpp src/chooser.cpp
  PUBLIC oa-kingdoms-ui-ingame-menus oa-formats-gui oa-formats-hpi
  PRIVATE oa-options oa-data-map-pack oa-data-saves oa-base-text oa-kingdoms-ui-frontend-players
    oa-kingdoms-ui-language oa-platform-shims)

if(BUILD_TESTING)
  add_library(oa-kingdoms-ui-screens-loadsave-test-bank INTERFACE)
  add_library(oa::kingdoms::ui::screens_loadsave_test_bank ALIAS oa-kingdoms-ui-screens-loadsave-test-bank)
  target_include_directories(oa-kingdoms-ui-screens-loadsave-test-bank INTERFACE tests)
  target_link_libraries(oa-kingdoms-ui-screens-loadsave-test-bank INTERFACE
    oa-kingdoms-data-persist oa-test-support)
  oa_add_module_test(kingdoms-ui-screens-loadsave tests/loadsave_test.cpp
    PRIVATE oa-kingdoms-ui-screens-loadsave oa-kingdoms-ui-screens-loadsave-test-bank
      oa-kingdoms-ui-language oa-test-support oa-test-game-data oa-formats-hpi oa-formats-gui
      oa-options)
  add_test(NAME kingdoms-ui-screens-loadsave-data COMMAND oa-kingdoms-ui-screens-loadsave-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-loadsave-data)
endif()

# The isolated profile uses the Linux Documents folder under a temporary HOME.
if(BUILD_TESTING AND TARGET oa-game AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    oa_add_kingdoms_native_check(native-kingdoms-loadsave
      ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_loadsave.py"
      $<TARGET_FILE:oa-game>)
  endif()
endif()
