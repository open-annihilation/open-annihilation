# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Starting a Kingdoms battle from the War Room: the launch reply's rules and
# stored plan, and the shared overlay route's install and removal for one battle.
add_library(oa-boneyards-kingdoms-launch src/launch.cpp src/crusades_battle.cpp)
add_library(oa::boneyards::kingdoms_launch ALIAS oa-boneyards-kingdoms-launch)
target_include_directories(oa-boneyards-kingdoms-launch PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-launch
  PUBLIC oa-boneyards-screens oa-boneyards-client oa-kingdoms-ui-frontend
  PRIVATE oa-boneyards-tunnel oa-kingdoms-netgame-launch oa-netgame-socket oa-options)
target_compile_features(oa-boneyards-kingdoms-launch PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-launch-test tests/launch_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-launch-test PRIVATE oa-boneyards-kingdoms-launch oa-kingdoms-netgame-launch oa-netgame-socket oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-launch COMMAND oa-boneyards-kingdoms-launch-test)

  add_executable(oa-boneyards-kingdoms-launch-crusades-battle-test tests/crusades_battle_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-launch-crusades-battle-test
    PRIVATE oa-boneyards-kingdoms-launch oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-launch-crusades-battle
    COMMAND oa-boneyards-kingdoms-launch-crusades-battle-test)

  if(TARGET oa-game AND TARGET oa-boneyards-test-relay)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-launch
        ${Python3_EXECUTABLE}
        "${open_annihilation_SOURCE_DIR}/src/kingdoms/app/tests/check_native_warroom_launch.py"
        --game $<TARGET_FILE:oa-game>
        --relay $<TARGET_FILE:oa-boneyards-test-relay>
        --work "${CMAKE_BINARY_DIR}/kingdoms-warroom-launch")
      if(TEST native-kingdoms-warroom-launch)
        set_tests_properties(native-kingdoms-warroom-launch PROPERTIES TIMEOUT 1200 PROCESSORS 4)
      endif()
      oa_kingdoms_hosting_checks(native-kingdoms-warroom-launch)
    endif()
  endif()
endif()
