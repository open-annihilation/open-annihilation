# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menus outside a battle. The message and startup groups
# handle dialogs, session discovery and opening the menus. The screen group
# has its body. The reject group opens the reject dialogue.
add_library(oa-kingdoms-ui-frontend
  src/ui-frontend-01.cpp
  src/ui-frontend-02.cpp
  src/ui-frontend-03.cpp
  src/ui-frontend-04.cpp
  src/ui-frontend-05.cpp
  src/ui-frontend-06.cpp
  src/ui-frontend-07.cpp
  src/ui-frontend-08.cpp
  src/ui-frontend-09.cpp)
add_library(oa::kingdoms::ui::frontend ALIAS oa-kingdoms-ui-frontend)
target_include_directories(oa-kingdoms-ui-frontend PUBLIC include)
target_link_libraries(oa-kingdoms-ui-frontend
  PUBLIC oa-kingdoms-core-game oa-kingdoms-core-ui oa-kingdoms-core-net
         oa-kingdoms-platform oa-netgame-transport
  PUBLIC oa-kingdoms-data-tdf
  PRIVATE oa-options oa-base-text)
target_compile_features(oa-kingdoms-ui-frontend PUBLIC cxx_std_20)

# The players' folders, shared by the campaign's name box and the skirmish's.
add_library(oa-kingdoms-ui-frontend-players src/player_folders.cpp)
add_library(oa::kingdoms::ui::frontend_players ALIAS oa-kingdoms-ui-frontend-players)
target_include_directories(oa-kingdoms-ui-frontend-players PUBLIC include)
target_link_libraries(oa-kingdoms-ui-frontend-players
  PRIVATE oa-base-text oa-formats-tdf oa-platform-shims oa-options)
target_compile_features(oa-kingdoms-ui-frontend-players PUBLIC cxx_std_20)

# Movie creation joins the frontend sound services to the video store.
add_library(oa-kingdoms-ui-frontend-movie src/movie_player.cpp)
add_library(oa::kingdoms::ui::frontend_movie ALIAS oa-kingdoms-ui-frontend-movie)
target_include_directories(oa-kingdoms-ui-frontend-movie PUBLIC include)
target_link_libraries(oa-kingdoms-ui-frontend-movie
  PUBLIC oa-kingdoms-ui-frontend oa-kingdoms-media-video
  PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-frontend-movie PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-frontend-players-test tests/player_folders_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-players-test
    PRIVATE oa-kingdoms-ui-frontend-players oa-test-support oa-options)
  add_test(NAME kingdoms-ui-frontend-players COMMAND oa-kingdoms-ui-frontend-players-test)

  add_executable(oa-kingdoms-ui-frontend-test
    tests/ui-frontend-01_test.cpp
    tests/ui-frontend-02_test.cpp
    tests/ui-frontend-03_test.cpp
    tests/ui-frontend-04_test.cpp
    tests/ui-frontend-07_test.cpp
    tests/ui-frontend-08_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-test
    PRIVATE oa-kingdoms-ui-frontend oa-test-support oa-options oa-boneyards-toolkit
            oa-formats-hpi oa-test-game-data)
  add_test(NAME kingdoms-ui-frontend COMMAND oa-kingdoms-ui-frontend-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-frontend)

  add_executable(oa-kingdoms-ui-frontend-05-test
    tests/ui-frontend-05_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-05-test
    PRIVATE oa-kingdoms-ui-frontend oa-test-support)
  add_test(NAME kingdoms-ui-frontend-05 COMMAND oa-kingdoms-ui-frontend-05-test)

  add_executable(oa-kingdoms-ui-frontend-06-test tests/ui-frontend-06_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-06-test PRIVATE oa-kingdoms-ui-frontend oa-test-support)
  add_test(NAME kingdoms-ui-frontend-06 COMMAND oa-kingdoms-ui-frontend-06-test)

  add_executable(oa-kingdoms-ui-frontend-09-test tests/ui-frontend-09_test.cpp)
  target_link_libraries(oa-kingdoms-ui-frontend-09-test
    PRIVATE oa-kingdoms-ui-frontend oa-test-support)
  add_test(NAME kingdoms-ui-frontend-09 COMMAND oa-kingdoms-ui-frontend-09-test)
endif()
