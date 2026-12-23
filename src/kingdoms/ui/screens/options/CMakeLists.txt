# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-kingdoms-ui-screens-options src/options.cpp src/defaults.cpp)
add_library(oa::kingdoms::ui::screens_options ALIAS oa-kingdoms-ui-screens-options)
target_include_directories(oa-kingdoms-ui-screens-options PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-options
  PUBLIC oa-formats-hpi oa-formats-gui oa-kingdoms-platform oa-platform-display-modes
  PRIVATE oa-platform-shims oa-kingdoms-data-defs-misc oa-kingdoms-data-languages oa-kingdoms-ui-text
    oa-kingdoms-ui-gui oa-kingdoms-ui-frontend oa-options oa-base-text)
target_compile_features(oa-kingdoms-ui-screens-options PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-options-test tests/options_test.cpp)
  target_include_directories(oa-kingdoms-ui-screens-options-test PRIVATE src)
  target_link_libraries(oa-kingdoms-ui-screens-options-test PRIVATE oa-kingdoms-ui-screens-options
    oa-kingdoms-data-languages oa-kingdoms-ui-frontend oa-kingdoms-ui-ingame-menus oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-options COMMAND oa-kingdoms-ui-screens-options-test)
  add_test(NAME kingdoms-ui-screens-options-data COMMAND oa-kingdoms-ui-screens-options-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-options-data)
endif()
