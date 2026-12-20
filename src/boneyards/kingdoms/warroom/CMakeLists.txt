# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms' War Room extension and its session on the shared Rover client with
# the Kingdoms profile. Registered with oa_add_extension(... GAME kingdoms) in
# cmake/OaBoneyards.cmake; links oa-kingdoms-app-extension (never oa-kingdoms-app).
add_library(oa-boneyards-kingdoms-warroom STATIC
  src/warroom.cpp
  src/warroom_extension.cpp)
add_library(oa::boneyards::kingdoms_warroom ALIAS oa-boneyards-kingdoms-warroom)
target_include_directories(oa-boneyards-kingdoms-warroom PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-warroom
  PUBLIC oa-boneyards-screens oa-kingdoms-app-extension oa-app-shell-includes
  PRIVATE oa-boneyards-client oa-boneyards-rover oa-base-game-loop oa-platform-shims oa-options)
target_compile_features(oa-boneyards-kingdoms-warroom PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-warroom-test tests/warroom_session_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-warroom-test
    PRIVATE oa-boneyards-kingdoms-warroom oa-boneyards-client oa-boneyards-rover
      oa-platform-shims oa-test-support oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-warroom-test PRIVATE
    "OA_KINGDOMS_WARROOM_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  add_test(NAME boneyards-kingdoms-warroom COMMAND oa-boneyards-kingdoms-warroom-test)
  set_tests_properties(boneyards-kingdoms-warroom PROPERTIES TIMEOUT 60)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-entry
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_warroom_entry.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_warroom_entry.replay")
      if(TEST native-kingdoms-warroom-entry)
        set_tests_properties(native-kingdoms-warroom-entry PROPERTIES TIMEOUT 120)
      endif()
    endif()
  endif()
endif()
