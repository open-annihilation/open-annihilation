# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared campaign Kingdoms players join together: the Darien territory
# map, its pictures and painted map, the crests, and the service's answers.
add_library(oa-boneyards-kingdoms-crusades src/crusades.cpp src/markers.cpp src/movies.cpp)
add_library(oa::boneyards::kingdoms_crusades ALIAS oa-boneyards-kingdoms-crusades)
target_include_directories(oa-boneyards-kingdoms-crusades PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-crusades
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-base-rand15 oa-ui-label-table oa-formats-fnt oa-formats-gaf oa-formats-hpi oa-formats-png oa-platform-shims
    oa-options oa::boneyards::rover_detail oa-kingdoms-present-palette oa-kingdoms-ui-gui
    oa-kingdoms-ui-language)
target_compile_features(oa-boneyards-kingdoms-crusades PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-crusades-markers-test tests/markers_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-crusades-markers-test PRIVATE
    oa-boneyards-kingdoms-ui-screens-by-meta oa-formats-gui oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-crusades-markers COMMAND oa-boneyards-kingdoms-crusades-markers-test)

  add_executable(oa-boneyards-kingdoms-crusades-marker-data-test tests/marker_data_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-crusades-marker-data-test PRIVATE
    oa-boneyards-kingdoms-crusades oa-base-rand15 oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-crusades-marker-pictures COMMAND oa-boneyards-kingdoms-crusades-marker-data-test)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-crusades-markers
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_crusades_markers.py"
        --game $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-warroom-crusades-markers)
        set_tests_properties(native-kingdoms-warroom-crusades-markers PROPERTIES TIMEOUT 180)
      endif()
    endif()
  endif()

  add_executable(oa-boneyards-kingdoms-crusades-test tests/crusades_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-crusades-test PRIVATE oa-boneyards-kingdoms-crusades oa-formats-png oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-crusades COMMAND oa-boneyards-kingdoms-crusades-test)

  add_executable(oa-boneyards-kingdoms-crusades-movies-test tests/movies_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-crusades-movies-test PRIVATE
    oa-boneyards-kingdoms-crusades oa-test-game-data oa-test-support oa-options)
  # The movie screens' parts run apart, so they run at once.
  add_test(NAME boneyards-kingdoms-crusades-movies COMMAND oa-boneyards-kingdoms-crusades-movies-test recorded)
  add_test(NAME boneyards-kingdoms-crusades-movies-files COMMAND oa-boneyards-kingdoms-crusades-movies-test files)
  add_test(NAME boneyards-kingdoms-crusades-movies-replay COMMAND oa-boneyards-kingdoms-crusades-movies-test replay)
  add_test(NAME boneyards-kingdoms-crusades-movies-turn COMMAND oa-boneyards-kingdoms-crusades-movies-test turn)
  add_test(NAME boneyards-kingdoms-crusades-movies-war COMMAND oa-boneyards-kingdoms-crusades-movies-test war)
  add_test(NAME kingdoms-crusades-movies-data COMMAND oa-boneyards-kingdoms-crusades-movies-test installed)
  oa_kingdoms_game_data_tests(kingdoms-crusades-movies-data)

  add_executable(oa-boneyards-kingdoms-crusades-install-test tests/crusades_install_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-crusades-install-test PRIVATE
    oa-boneyards-kingdoms-crusades oa-boneyards-kingdoms-warroom oa-test-game-data
    oa-test-support oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-crusades-install-test PRIVATE
    "OA_KINGDOMS_CRUSADES_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  add_test(NAME kingdoms-crusades-territory-data COMMAND oa-boneyards-kingdoms-crusades-install-test)
  oa_kingdoms_game_data_tests(kingdoms-crusades-territory-data)
endif()
