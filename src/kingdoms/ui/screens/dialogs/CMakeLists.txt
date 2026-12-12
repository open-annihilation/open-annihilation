# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms message boxes. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-dialogs src/dialogs.cpp)
add_library(oa::kingdoms::ui::screens_dialogs ALIAS oa-kingdoms-ui-screens-dialogs)
target_include_directories(oa-kingdoms-ui-screens-dialogs PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-dialogs PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-dialogs PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-dialogs-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-dialogs-test PRIVATE oa-kingdoms-ui-screens-dialogs oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-dialogs COMMAND oa-kingdoms-ui-screens-dialogs-test)
endif()
