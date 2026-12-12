# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Mouse, keyboard and commands in a Kingdoms battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-input src/input.cpp)
add_library(oa::kingdoms::ui::input ALIAS oa-kingdoms-ui-input)
target_include_directories(oa-kingdoms-ui-input PUBLIC include)
target_link_libraries(oa-kingdoms-ui-input PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-input PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-input-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-input-test PRIVATE oa-kingdoms-ui-input oa-test-support oa-options)
  add_test(NAME kingdoms-ui-input COMMAND oa-kingdoms-ui-input-test)
endif()
