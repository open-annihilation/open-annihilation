# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room's update and login consoles: one dialogue of the game's
# multiplayer screens over the shared login and update-pass models. The
# shared panel parts read the console's controls and paint its progress bar.
add_library(oa-boneyards-kingdoms-ui-screens-by-shell src/by_shell.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_shell ALIAS oa-boneyards-kingdoms-ui-screens-by-shell)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-shell PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-kingdoms-ui-gui oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-shell PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-shell-test tests/shell_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-shell oa-boneyards-kingdoms-ui-screens-by-war-stage
      oa-boneyards-client oa-kingdoms-app oa-kingdoms-ui-gui oa-kingdoms-present-palette
      oa-platform-shims oa-test-support oa-test-game-data oa-options)
  if(OA_BUILD_PLATFORM)
    # A static link reads in order: the fixture, the game library it uses, the
    # renderer host that library reaches, and the host's pattern.
    target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell-test PRIVATE
      oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
      oa-app-render-pattern)
  endif()
  oa_copy_text_fonts(oa-boneyards-kingdoms-ui-screens-by-shell-test
    "$<TARGET_FILE_DIR:oa-boneyards-kingdoms-ui-screens-by-shell-test>")
  add_test(NAME boneyards-kingdoms-ui-screens-by-shell
    COMMAND oa-boneyards-kingdoms-ui-screens-by-shell-test)
  add_test(NAME kingdoms-ui-screens-by-shell-data
    COMMAND oa-boneyards-kingdoms-ui-screens-by-shell-test --data)
  set_tests_properties(boneyards-kingdoms-ui-screens-by-shell
    kingdoms-ui-screens-by-shell-data PROPERTIES TIMEOUT 60)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-by-shell-data)
endif()
