# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms screen shell around a battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-shell src/shell.cpp)
add_library(oa::kingdoms::ui::shell ALIAS oa-kingdoms-ui-shell)
target_include_directories(oa-kingdoms-ui-shell PUBLIC include)
target_link_libraries(oa-kingdoms-ui-shell PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-shell PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-shell-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-shell-test PRIVATE oa-kingdoms-ui-shell oa-test-support oa-options)
  add_test(NAME kingdoms-ui-shell COMMAND oa-kingdoms-ui-shell-test)
endif()
