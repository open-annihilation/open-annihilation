# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_ui_frontend_state LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-ui-frontend-state src/dispatcher.cpp src/app_modes.cpp src/main_menu.cpp
  src/game_entry.cpp src/initialization.cpp src/skirmish_ui.cpp src/map_selection.cpp
  src/oa_button_place.cpp
  PUBLIC oa-core-types oa-data-match-rules oa-platform-preferences
  PRIVATE oa-base-game-math oa-data-campaign oa-data-map-pack oa-data-mod-profile)
if(TARGET oa-options)
  target_link_libraries(oa-ui-frontend-state PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  add_executable(oa-frontend-state-test tests/dispatcher_test.cpp)
  target_link_libraries(oa-frontend-state-test PRIVATE oa-ui-frontend-state)
  add_test(NAME frontend-state-dispatcher COMMAND oa-frontend-state-test)
  add_executable(oa-map-selection-test tests/map_selection_test.cpp)
  target_link_libraries(oa-map-selection-test PRIVATE oa-ui-frontend-state oa-ui-frontend-multiplayer)
  add_test(NAME frontend-map-selection COMMAND oa-map-selection-test)
  add_executable(oa-skirmish-ui-test tests/skirmish_ui_test.cpp)
  target_link_libraries(oa-skirmish-ui-test PRIVATE oa-ui-frontend-state)
  add_test(NAME frontend-skirmish-ui COMMAND oa-skirmish-ui-test)
  add_executable(oa-button-place-test tests/oa_button_place_test.cpp)
  target_link_libraries(oa-button-place-test PRIVATE oa-ui-frontend-state)
  add_test(NAME frontend-oa-button-place COMMAND oa-button-place-test)
  oa_add_module_test(frontend-initialization tests/initialization_test.cpp
    PRIVATE oa-ui-frontend-state)
  add_executable(oa-game-entry-test tests/game_entry_test.cpp)
  target_link_libraries(oa-game-entry-test PRIVATE oa-ui-frontend-state)
  add_test(NAME frontend-game-entry COMMAND oa-game-entry-test)
  add_executable(oa-main-menu-test tests/main_menu_test.cpp)
  target_link_libraries(oa-main-menu-test PRIVATE oa-ui-frontend-state)
  add_test(NAME frontend-main-menu COMMAND oa-main-menu-test)

  oa_add_module_test(frontend-alliance-members tests/alliance_members_test.cpp
    PRIVATE oa-ui-frontend-state)
endif()
