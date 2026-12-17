# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms message boxes.
add_library(oa-kingdoms-ui-screens-dialogs src/dialogs.cpp)
add_library(oa::kingdoms::ui::screens_dialogs ALIAS oa-kingdoms-ui-screens-dialogs)
target_include_directories(oa-kingdoms-ui-screens-dialogs PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-dialogs
  PUBLIC oa-formats-gui oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-data-languages
  PRIVATE oa-formats-hpi oa-kingdoms-present-core oa-options)
target_compile_features(oa-kingdoms-ui-screens-dialogs PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-dialogs-test tests/dialogs_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-dialogs-test
    PRIVATE oa-kingdoms-ui-screens-dialogs oa-formats-hpi
            oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-dialogs COMMAND oa-kingdoms-ui-screens-dialogs-test)
  add_test(NAME kingdoms-ui-screens-dialogs-data COMMAND oa-kingdoms-ui-screens-dialogs-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-dialogs-data)
endif()
