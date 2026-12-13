# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms game runtime: the options it honours, the archive mount, the
# main menu and what this start cannot do. It registers its start, so
# open-annihilation --game kingdoms runs it (cmake/OaGameStarts.cmake).
add_library(oa-kingdoms-app src/app.cpp)
add_library(oa::kingdoms::app ALIAS oa-kingdoms-app)
target_include_directories(oa-kingdoms-app PUBLIC include)
target_link_libraries(oa-kingdoms-app PUBLIC oa-app-shell-game PRIVATE oa-formats-hpi
  oa-formats-gui oa-platform-shims oa-platform-preferences oa-options oa-kingdoms-ui-shell)
target_compile_features(oa-kingdoms-app PUBLIC cxx_std_20)
oa_add_game_start(kingdoms LIBRARY oa-kingdoms-app
  START oa::kingdoms::app::start_from_command_line HEADER oa/kingdoms/app/start.hpp)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-app-test tests/runtime_test.cpp)
  target_link_libraries(oa-kingdoms-app-test PRIVATE oa-kingdoms-app oa-formats-hpi oa-test-support
    oa-options)
  add_test(NAME kingdoms-app COMMAND oa-kingdoms-app-test)

  add_executable(oa-kingdoms-app-data-test tests/install_test.cpp)
  target_link_libraries(oa-kingdoms-app-data-test PRIVATE oa-kingdoms-app oa-formats-hpi
    oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-app-data COMMAND oa-kingdoms-app-data-test)
  oa_kingdoms_game_data_tests(kingdoms-app-data)
  set_tests_properties(kingdoms-app-data PROPERTIES TIMEOUT 180)

  # The game itself, each run held to its exit status, its whole standard
  # output and its whole standard error (tests/check_native_start.py), with
  # a HOME of its own. The plain start reaches the main menu of the
  # installation and prints the report, from OA_KINGDOMS_GAME_DIR and, with
  # that variable removed, from --game-dir; a match it cannot play is refused
  # by name, with status 2, before anything is read, and writes no trace.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(TARGET oa-game AND Python3_Interpreter_FOUND)
    set(oa_kingdoms_checks "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
    file(WRITE "${oa_kingdoms_checks}/main-menu.txt"
      "Total Annihilation: Kingdoms\n"
      "Archives mounted: 16\n"
      "main menu\n"
      "MainMenu\n"
      "Version\n"
      "PlayComputer\n"
      "PlayStory\n"
      "Options\n"
      "PlayPlayer\n"
      "HelpText\n"
      "Exit\n"
      "Credits\n"
      "The intro is not played.\n"
      "The main menu is not drawn, and its buttons do not open a game.\n"
      "No skirmish, campaign, saved game, sound or network game can be started.\n")
    file(WRITE "${oa_kingdoms_checks}/refused-match.txt"
      "Kingdoms cannot do what --headless-check asks yet. This start takes only --game, "
      "--game-dir, --skip-intro, --mute and --preferences-file.\n")
    set(oa_kingdoms_start_check ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_start.py")
    oa_add_kingdoms_native_check(native-kingdoms-main-menu ${oa_kingdoms_start_check} --status 0
      --stdout "${oa_kingdoms_checks}/main-menu.txt" --home "${oa_kingdoms_checks}/main-menu-home"
      -- $<TARGET_FILE:oa-game> --game kingdoms --skip-intro --mute)
    oa_add_kingdoms_native_check(native-kingdoms-main-menu-folder ${oa_kingdoms_start_check}
      --status 0 --stdout "${oa_kingdoms_checks}/main-menu.txt"
      --home "${oa_kingdoms_checks}/main-menu-folder-home" --unset OA_KINGDOMS_GAME_DIR
      -- $<TARGET_FILE:oa-game> --game kingdoms --game-dir "${OA_KINGDOMS_GAME_DIR}" --skip-intro
      --mute)
    oa_add_kingdoms_native_check(native-kingdoms-refuses-match ${oa_kingdoms_start_check} --status 2
      --stderr "${oa_kingdoms_checks}/refused-match.txt"
      --absent "${oa_kingdoms_checks}/refused-match.trace"
      --home "${oa_kingdoms_checks}/refused-match-home"
      -- $<TARGET_FILE:oa-game> --game kingdoms --headless-check --match-ticks 300 --seed 7
      --trace-digest "${oa_kingdoms_checks}/refused-match.trace")
    foreach(check IN ITEMS native-kingdoms-main-menu native-kingdoms-main-menu-folder
        native-kingdoms-refuses-match)
      if(TEST ${check})
        set_tests_properties(${check} PROPERTIES TIMEOUT 120)
      endif()
    endforeach()
  endif()
endif()
