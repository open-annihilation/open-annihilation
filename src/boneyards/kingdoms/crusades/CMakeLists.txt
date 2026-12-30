# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared campaign Kingdoms players join together: the Darien territory
# map, its pictures and painted map, the crests, and the service's answers.
oa_add_module_library(oa-boneyards-kingdoms-crusades src/crusades.cpp src/markers.cpp
  src/movies.cpp
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-base-rand15 oa-ui-label-table oa-formats-fnt oa-formats-gaf oa-formats-hpi
    oa-formats-png oa-platform-shims oa-options oa::boneyards::rover_detail
    oa-kingdoms-present-palette oa-kingdoms-ui-gui)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-kingdoms-crusades-markers tests/markers_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-formats-gui oa-test-support oa-options)
  oa_add_module_test(boneyards-kingdoms-crusades-marker-pictures tests/marker_data_test.cpp
    PRIVATE oa-boneyards-kingdoms-crusades oa-base-rand15 oa-test-support oa-options)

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

  oa_add_module_test(boneyards-kingdoms-crusades tests/crusades_test.cpp
    PRIVATE oa-boneyards-kingdoms-crusades oa-formats-png oa-test-support oa-options)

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

  oa_add_module_test(kingdoms-crusades-territory-data tests/crusades_install_test.cpp
    PRIVATE oa-boneyards-kingdoms-crusades oa-boneyards-kingdoms-warroom oa-test-game-data
      oa-test-support oa-options)
  target_compile_definitions(oa-kingdoms-crusades-territory-data-test PRIVATE
    "OA_KINGDOMS_CRUSADES_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  oa_kingdoms_game_data_tests(kingdoms-crusades-territory-data)
endif()
