# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room's house screens over the shared Boneyards service. The
# multiplayer screens show them through WarRoomDialogue, so only that header's
# target is linked here.
add_library(oa-boneyards-kingdoms-ui-screens-by-houses STATIC
  src/crest.cpp
  src/house_dialogues.cpp
  src/houses.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_houses ALIAS oa-boneyards-kingdoms-ui-screens-by-houses)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-houses PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-houses
  PUBLIC oa-boneyards-screens oa-boneyards-kingdoms-ui-screens-by-nni
    oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-boneyards-kingdoms-crusades oa-boneyards-kingdoms-ui-screens-by-profile
    oa-kingdoms-ui-gui oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-houses PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # How the screens read the server's answers, against recorded cases.
  add_executable(oa-boneyards-kingdoms-ui-screens-by-houses-test tests/houses_test.cpp)
  target_include_directories(oa-boneyards-kingdoms-ui-screens-by-houses-test PRIVATE src)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-houses-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-houses oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-houses
    COMMAND oa-boneyards-kingdoms-ui-screens-by-houses-test)

  # The crest's numbers, against recorded cases.
  add_executable(oa-boneyards-kingdoms-ui-screens-by-houses-crest-test tests/crest_test.cpp)
  target_include_directories(oa-boneyards-kingdoms-ui-screens-by-houses-crest-test PRIVATE src)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-houses-crest-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-houses oa-boneyards-kingdoms-crusades
      oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-houses-crest
    COMMAND oa-boneyards-kingdoms-ui-screens-by-houses-crest-test)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-crest-arrows
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_crest_arrows.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/../../../warroom/tests/data/kingdoms_house_create.replay")
      if(TEST native-kingdoms-crest-arrows)
        set_tests_properties(native-kingdoms-crest-arrows PROPERTIES TIMEOUT 300)
      endif()
    endif()
  endif()
endif()
