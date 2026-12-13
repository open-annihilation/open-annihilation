# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menus outside a battle. The message and startup groups
# handle dialogs, session discovery and opening the menus.
add_library(oa-kingdoms-ui-frontend
  src/ui-frontend-01.cpp
  src/ui-frontend-02.cpp
  src/ui-frontend-03.cpp
  src/ui-frontend-04.cpp
  src/ui-frontend-08.cpp)
add_library(oa::kingdoms::ui::frontend ALIAS oa-kingdoms-ui-frontend)
target_include_directories(oa-kingdoms-ui-frontend PUBLIC include)
target_link_libraries(oa-kingdoms-ui-frontend
  PUBLIC oa-kingdoms-core-game oa-kingdoms-core-ui oa-kingdoms-core-net
         oa-kingdoms-platform oa-netgame-transport
  PUBLIC oa-kingdoms-data-tdf
  PRIVATE oa-options oa-boneyards-screens)
target_compile_features(oa-kingdoms-ui-frontend PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-frontend-test
    tests/ui-frontend-01_test.cpp
    tests/ui-frontend-02_test.cpp
    tests/ui-frontend-03_test.cpp
    tests/ui-frontend-04_test.cpp
    tests/ui-frontend-08_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-test
    PRIVATE oa-kingdoms-ui-frontend oa-test-support oa-options oa-boneyards-toolkit
            oa-boneyards-screens oa-formats-hpi oa-test-game-data)
  add_test(NAME kingdoms-ui-frontend COMMAND oa-kingdoms-ui-frontend-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-frontend)
endif()
