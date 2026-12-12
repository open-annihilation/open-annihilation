# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms options screens. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-options src/options.cpp)
add_library(oa::kingdoms::ui::screens_options ALIAS oa-kingdoms-ui-screens-options)
target_include_directories(oa-kingdoms-ui-screens-options PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-options PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-options PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-options-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-options-test PRIVATE oa-kingdoms-ui-screens-options oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-options COMMAND oa-kingdoms-ui-screens-options-test)
endif()
