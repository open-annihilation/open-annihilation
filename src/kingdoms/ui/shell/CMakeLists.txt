# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms screen shell: the main menu opened from a parsed screen.
add_library(oa-kingdoms-ui-shell src/shell.cpp)
add_library(oa::kingdoms::ui::shell ALIAS oa-kingdoms-ui-shell)
target_include_directories(oa-kingdoms-ui-shell PUBLIC include)
target_link_libraries(oa-kingdoms-ui-shell PUBLIC oa-formats-gui PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-shell PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-shell-test tests/shell_test.cpp)
  target_link_libraries(oa-kingdoms-ui-shell-test PRIVATE oa-kingdoms-ui-shell oa-test-support
    oa-options)
  add_test(NAME kingdoms-ui-shell COMMAND oa-kingdoms-ui-shell-test)

  add_executable(oa-kingdoms-ui-shell-data-test tests/menu_data_test.cpp)
  target_link_libraries(oa-kingdoms-ui-shell-data-test PRIVATE oa-kingdoms-ui-shell oa-formats-hpi
    oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-shell-data COMMAND oa-kingdoms-ui-shell-data-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-shell-data)
  set_tests_properties(kingdoms-ui-shell-data PROPERTIES TIMEOUT 180)
endif()
